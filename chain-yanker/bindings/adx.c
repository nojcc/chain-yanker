#include "bindings/adx.h"

#include <math.h>
#include <string.h>

enum { FORMAT_ADX = 3, SAMPLE_BITS = 4, VERSION = 4, FLAG_SCRAMBLED = 8 };

/* Where the loop is in the header. */
enum { LOOP_OFFSET = 32 };

/* The numbers in a file have their highest byte first. */
static unsigned int Read16(const unsigned char* at) {
    return (unsigned int)at[0] << 8 | at[1];
}

static unsigned int Read32(const unsigned char* at) {
    return Read16(at) << 16 | Read16(at + 2);
}

/* The original's arithmetic, which is in single precision and drops the fraction. */
static void FindFactors(int cutoff, int rate, int factors[2]) {
    const float root = sqrtf(2.0f);
    const float a = root - cosf((float)cutoff * 6.2831850051879883f / (float)rate);
    const float b = root - 1.0f;
    const float c = (a - sqrtf((a + b) * (a - b))) / b;
    factors[0] = (int)(c * 8192.0f);
    factors[1] = (int)(-c * c * 4096.0f);
}

const char* Adx_ReadHeader(const unsigned char* data, size_t size, AdxInfo* info) {
    static const char end[] = "(c)CRI";
    unsigned int offset;
    memset(info, 0, sizeof(*info));
    if (size < 20 || Read16(data) != 0x8000) {
        return "it isn't an ADX file";
    }
    offset = Read16(data + 2) + 4;
    if (offset <= size && (offset < 20 + sizeof(end) - 1 || memcmp(data + offset - 6, end, 6) != 0)) {
        return "its header has no end";
    }
    info->dataOffset = (int)offset;
    info->channels = data[7];
    info->rate = (int)Read32(data + 8);
    info->length = (int)Read32(data + 12);
    info->isScrambled = data[19] == FLAG_SCRAMBLED;
    if (data[4] != FORMAT_ADX || data[5] != ADX_BLOCK_SIZE || data[6] != SAMPLE_BITS || data[18] != VERSION ||
        (data[19] != 0 && !info->isScrambled)) {
        return "it's a kind of ADX file that isn't supported";
    }
    if (info->channels < 1 || info->channels > ADX_MAX_CHANNELS || info->rate < 1 || info->length < 1) {
        return "its header is wrong";
    }
    if (offset >= ADX_HEADER_SIZE + 6 && size >= ADX_HEADER_SIZE && Read32(data + LOOP_OFFSET + 4) != 0) {
        info->hasLoop = 1;
        info->loopStart = (int)Read32(data + LOOP_OFFSET + 8);
        info->loopEnd = (int)Read32(data + LOOP_OFFSET + 16);
        if (info->loopStart < 0 || info->loopStart % ADX_BLOCK_LENGTH != 0 || info->loopEnd <= info->loopStart ||
            info->loopEnd > info->length) {
            return "its loop is wrong";
        }
    }
    FindFactors((int)Read16(data + 16), info->rate, info->factors);
    return NULL;
}

AdxKey Adx_MakeKey(const char* word, const short table[ADX_TABLE_LENGTH]) {
    int numbers[3];
    AdxKey key;
    int i;
    for (i = 0; i < 3; i++) {
        const char* at;
        numbers[i] = table[0x100 * (i + 1)];
        for (at = word; *at != '\0'; at++) {
            const int factor = table[0x80 + (signed char)*at];
            numbers[i] = table[(unsigned int)(numbers[i] * factor) % ADX_TABLE_LENGTH];
        }
    }
    key.start = numbers[0];
    key.factor = numbers[1];
    key.step = numbers[2];
    return key;
}

AdxState Adx_Start(const AdxInfo* info, const AdxKey* key) {
    AdxState state;
    memset(&state, 0, sizeof(state));
    if (info->isScrambled) {
        state.scramble = key->start;
    }
    return state;
}

static int Clamp(int value) {
    return value < -0x8000 ? -0x8000 : value > 0x7FFF ? 0x7FFF : value;
}

int Adx_Decode(const AdxInfo* info, const AdxKey* key, AdxState* state, const unsigned char* data, int count,
               short* samples) {
    int block, channel, i;
    for (block = 0; block < count; block++) {
        for (channel = 0; channel < info->channels; channel++, data += ADX_BLOCK_SIZE) {
            int* last = state->last[channel];
            int scale = (int)Read16(data);
            if (scale & 0x8000) {
                return block;
            }
            if (info->isScrambled) {
                scale ^= state->scramble;
                state->scramble = (state->scramble * key->factor + key->step) & 0x7FFF;
            }
            scale = (scale & 0x1FFF) + 1;
            for (i = 0; i < ADX_BLOCK_LENGTH; i++) {
                const int bits = data[2 + i / 2] >> (i % 2 ? 0 : 4) & 15;
                const int guess = (info->factors[0] * last[0] + info->factors[1] * last[1]) >> 12;
                const int sample = Clamp(guess + (bits - (bits & 8) * 2) * scale);
                last[1] = last[0];
                last[0] = sample;
                samples[(block * ADX_BLOCK_LENGTH + i) * info->channels + channel] = (short)sample;
            }
        }
    }
    return block;
}
