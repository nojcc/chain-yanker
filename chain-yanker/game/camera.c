/* The part of the camera that the decompilation has no C for, and a place for it while there's no player. */
#include "game/camera.h"

#include "bindings/vu0.h"
#include "game/draw.h"
#include "game/layout.h"
#include "godhand/cCamManager.h"
#include "godhand/cPlCamera.h"
#include "godhand/gameWork.h"
#include "ps2/libc.h"

/* What the camera's matrices are for. The original makes three more, for finding what is outside the picture. The port
 * doesn't leave anything out for that. */
enum { TO_PICTURE = 0, FROM_VIEW = 4, TO_VIEW = 5 };

/* The size of the picture, whole and as a float */
extern int D_003C1180;
extern float D_003C1190;

void MtxMultiply(void* out, void* a, void* b);
void cCamera_calcViewMatrix(struct cCamera* self);
cVec* cCamera__calcRotation(cVec* out, struct cCamera* self, cVec* from, cVec* to);
void cPlCamera_SetNormalZoomOutMode(struct cPlCamera* self, cPlCamPose* pose, int isKept);
/* Makes the matrix from what the camera sees to the picture and its depths. */
void func_0030AA40(void* matrix, float scale, float x, float y, float middleX, float middleY, float depthFar,
                   float depthNear, float nearest, float farthest);

static void Shake(float* place, const cCamVib* shake) {
    if (shake->count != 0) {
        *place += shake->amp * capVu0Sin(shake->phase);
    }
}

void cCamera_update(struct cCamera* self) {
    const float nearest = 0.1f, farthest = 600.0f;
    /* The nearest depth, for an angle of 31 degrees. It's less for a wider one. */
    const float depth = 2031585.0f / (self->fov + self->fov) * 2.0f;
    const float slope = tanf(self->fov * 3.1415927f / 360.0f);
    const float scale = D_003C1190 / D_00586B88 * 0.5f / slope;
    float* view = self->mtx[TO_VIEW];
    cVec rotation;
    func_0030AA40(self->mtx[FROM_VIEW], scale, (float)D_003C1180 / 640.0f, D_00586B88, 2048.0f, 2048.0f, 1.0f, depth,
                  nearest, farthest);
    self->mtx[FROM_VIEW][0] = -self->mtx[FROM_VIEW][0];
    self->mtx[FROM_VIEW][5] = -self->mtx[FROM_VIEW][5];
    cCamera__calcRotation(&rotation, self, &self->eye, &self->target);
    self->rot.x = rotation.x;
    self->rot.y = rotation.y;
    self->rot.z = rotation.z;
    cCamera_calcViewMatrix(self);
    Shake(&view[13], &self->vib[1]);
    Shake(&view[12], &self->vib[0]);
    MtxMultiply(self->mtx[TO_PICTURE], self->mtx[FROM_VIEW], view);
}

void Camera_PlaceAtStart(void) {
    static cGameObj player;
    static cVec place;
    GameWork* work = &D_007474A0;
    void* last = work->playerObj;
    place.x = work->startPos[0];
    place.y = work->startPos[1];
    place.z = work->startPos[2];
    place.w = 1.0f;
    memset(&player, 0, sizeof(player));
    player.pos = &place;
    player.rot.y = work->startAngle;
    /* The camera asks for the player, so there is one while it's placed. */
    work->playerObj = (void*)&player;
    cPlCamera_SetNormalZoomOutMode(&D_00463050.player, NULL, 0);
    work->playerObj = last;
}
