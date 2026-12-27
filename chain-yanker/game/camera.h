/* The camera. The game keeps the current one in D_005CAFF0, with the matrix that draws the world first in it. */
#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cCamera.h"

/* Works out the camera's matrices from where it is, what it looks at and how much it sees. */
void cCamera_update(struct cCamera* self);

#ifdef __cplusplus
}
#endif

#endif
