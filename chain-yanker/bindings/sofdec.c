#include "bindings/sofdec.h"

/* The byte after 00 00 01. */
enum { CODE_END = 0xB9, CODE_PACK = 0xBA, CODE_SYSTEM = 0xBB, CODE_SOUND = 0xC0, CODE_VIDEO = 0xE0 };

enum { START_SIZE = 4, PACK_SIZE = 12, LENGTH_SIZE = 2, MAX_STUFFING = 16 };

/* Skips what a packet has ahead of a stream's bytes: stuffing, the size of the decoder's buffer
 * and up to two times. Returns 0 if it's something else. */
static int SkipHeader(SofdecPacket* packet) {
    const unsigned char* data = packet->data;
    const unsigned char* end = data + packet->size;
    ptrdiff_t times;
    int i;
    for (i = 0; i < MAX_STUFFING && data < end && *data == 0xFF; i++) {
        data++;
    }
    if (end - data >= 2 && *data >> 6 == 1) {
        data += 2;
    }
    if (data == end) {
        return 0;
    }
    times = *data >> 4 == 2 ? 5 : *data >> 4 == 3 ? 10 : *data == 0x0F ? 1 : 0;
    if (times == 0 || times > end - data) {
        return 0;
    }
    packet->data = data + times;
    packet->size = (size_t)(end - packet->data);
    return 1;
}

int Sofdec_ReadPacket(const unsigned char* data, size_t size, SofdecPacket* packet) {
    size_t length;
    int code;
    if (size < START_SIZE) {
        return 0;
    }
    code = data[3];
    if (data[0] != 0 || data[1] != 0 || data[2] != 1 || code < CODE_END) {
        return -1;
    }
    packet->stream = SOFDEC_OTHER;
    packet->data = data + START_SIZE;
    packet->size = 0;
    if (code == CODE_END) {
        packet->stream = SOFDEC_END;
        return START_SIZE;
    }
    if (size < START_SIZE + LENGTH_SIZE) {
        return 0;
    }
    if (code == CODE_PACK) {
        /* MPEG-2 has another kind, which starts with other bits. */
        return data[4] >> 4 != 2 ? -1 : size < PACK_SIZE ? 0 : PACK_SIZE;
    }
    length = (size_t)data[4] << 8 | data[5];
    if (size < START_SIZE + LENGTH_SIZE + length) {
        return 0;
    }
    packet->data += LENGTH_SIZE;
    packet->size = length;
    if (code == CODE_VIDEO || code == CODE_SOUND) {
        packet->stream = code == CODE_VIDEO ? SOFDEC_VIDEO : SOFDEC_SOUND;
        if (!SkipHeader(packet)) {
            return -1;
        }
    }
    return (int)(START_SIZE + LENGTH_SIZE + length);
}
