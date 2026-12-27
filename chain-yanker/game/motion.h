/* Motions: they move the bones of a model, frame by frame. */
#ifndef GAME_MOTION_H
#define GAME_MOTION_H

#include "godhand/cObjBase.h"

/* Starts a motion at a frame, with its sequence. For so many frames, the model goes over into it from where its bones
 * are. The step is how many frames of the motion one frame of the game is. Returns 0 if it isn't a motion. */
int setMotionInfo(cObjBase* self, char* motion, struct SEQ_DATA_HEADER_1* sequence, unsigned int blend, float step,
                  float start, unsigned short flags);

/* Goes on with the motion for a frame. Returns 1 when it's at its end. Then it starts again, if it's made for that. */
int moveMotion(void* object);

/* Bends a model's legs so that its feet stay where the motion has them, or on the floor if that's higher. */
void IK_InverseKinematics(void* ik, void* object);

/* The same as setMotionInfo, at the object's own speed. It also stops the effects of the last motion. */
void func_002A8578(void* object, int motion, int sequence, int blend, float start, int flags, int keepsEffects);

#endif
