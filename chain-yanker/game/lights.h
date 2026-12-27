/* A room's settings for light and fog, and the colour of its sky. Scenery only
 * gets the light that is the same everywhere. Models with bones also get up to three lights from a place or direction.
 */
#ifndef GAME_LIGHTS_H
#define GAME_LIGHTS_H

#include "bindings/drawing.h"
#include "godhand/cModel.h"
#include "godhand/cWorldLight.h"

extern cWorldLight D_00604700;

int LightData_Load(cWorldLightBlob4* header);                     /* reads a room's settings from its file */
void func_002D6F40(cWorldLight* self);                            /* does that, or takes settings for any room */
void cWorldLight_Light_curent_set(cWorldLight* self, int number); /* chooses one of the eight settings */
void cWorldLight_Move(cWorldLight* self);

/* Chooses the three strongest lights for a model, and works out how they shine on it. The decompilation has no C yet
 * for this and func_0014DFD8, and the original of this leaves the result in the lights' own memory. */
void func_0014D828(cModel* model, cWorldLight* self, DrawLights* result);

/* The colour of the fog now: red, green and blue from the lowest byte on. */
unsigned int Lights_FogColor(void);

#endif
