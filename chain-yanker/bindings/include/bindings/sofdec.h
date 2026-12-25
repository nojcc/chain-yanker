/* Takes a Sofdec movie apart, CRI's format for video with sound. docs/movies.md describes it. */
#ifndef BINDINGS_SOFDEC_H
#define BINDINGS_SOFDEC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* What a packet belongs to: the first video or sound of the file, something else, or its end. */
typedef enum SofdecKind { SOFDEC_OTHER, SOFDEC_VIDEO, SOFDEC_SOUND, SOFDEC_END } SofdecKind;

typedef struct SofdecPacket {
    SofdecKind stream;
    const unsigned char* data; /* the stream's next bytes, for video and sound */
    size_t size;
} SofdecPacket;

/* Reads the packet at the start of the data. Returns how many bytes it takes up, 0 if it isn't
 * all there, or -1 if this isn't a packet. */
int Sofdec_ReadPacket(const unsigned char* data, size_t size, SofdecPacket* packet);

#ifdef __cplusplus
}
#endif

#endif
