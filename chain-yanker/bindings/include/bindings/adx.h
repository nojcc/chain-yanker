/* Decodes ADX, CRI's format for music. docs/sound.md describes it. */
#ifndef BINDINGS_ADX_H
#define BINDINGS_ADX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A block holds this many samples of one channel. */
enum { ADX_BLOCK_SIZE = 18, ADX_BLOCK_LENGTH = 32, ADX_MAX_CHANNELS = 2 };

/* The most that Adx_ReadHeader needs of a file. */
enum { ADX_HEADER_SIZE = 56 };

/* What a header says. Lengths and places are in samples a channel. */
typedef struct AdxInfo {
    int channels;
    int rate;
    int length;
    int dataOffset; /* where the first block is, in bytes */
    int hasLoop;
    int loopStart;
    int loopEnd; /* the first one that isn't played any more */
    int isScrambled;
    int factors[2]; /* how much of the last two samples goes into the next, in 1/4096 */
} AdxInfo;

/* Reads the start of a file. Returns NULL, or why it can't be decoded. */
const char* Adx_ReadHeader(const unsigned char* data, size_t size, AdxInfo* info);

/* The numbers that unscramble the blocks. All 0 for a file that isn't scrambled. */
typedef struct AdxKey {
    int start, factor, step;
} AdxKey;

/* Works a key out of a word and a table of numbers. */
enum { ADX_TABLE_LENGTH = 1024 };
AdxKey Adx_MakeKey(const char* word, const short table[ADX_TABLE_LENGTH]);

/* Where a decoder is. A copy of it can take the decoder back there. */
typedef struct AdxState {
    int last[ADX_MAX_CHANNELS][2]; /* the last sample and the one before it */
    int scramble;
} AdxState;

AdxState Adx_Start(const AdxInfo* info, const AdxKey* key);

/* Decodes count blocks of each channel, ADX_BLOCK_LENGTH samples a block, a value for
 * each channel at a time. Returns how many there were before the mark that ends a file. */
int Adx_Decode(const AdxInfo* info, const AdxKey* key, AdxState* state, const unsigned char* data, int count,
               short* samples);

#ifdef __cplusplus
}
#endif

#endif
