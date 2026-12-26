/* The camera. The game keeps the current one in D_005CAFF0, with the matrix that draws the world first in it. */
#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cCamera.h"

/* Works out the camera's matrices from where it is, what it looks at and how much it sees. */
void cCamera_update(struct cCamera* self);

/* Puts the camera where it is when the player has just come into a room: behind the place where the player starts.
 * It stays there, because the port doesn't have the player yet. */
void Camera_PlaceAtStart(void);

#ifdef __cplusplus
}
#endif

#endif
