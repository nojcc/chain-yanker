/* A room's settings for light and fog, and the colour of its sky. The port doesn't have the lights that shine on
 * things from a place, only the light that is the same everywhere. */
#ifndef GAME_LIGHTS_H
#define GAME_LIGHTS_H

#include "godhand/cWorldLight.h"

extern cWorldLight D_00604700;

int LightData_Load(cWorldLightBlob4* header);                     /* reads a room's settings from its file */
void func_002D6F40(cWorldLight* self);                            /* does that, or takes settings for any room */
void cWorldLight_Light_curent_set(cWorldLight* self, int number); /* chooses one of the eight settings */
void cWorldLight_Move(cWorldLight* self);

/* The colour of the fog now: red, green and blue from the lowest byte on. */
unsigned int Lights_FogColor(void);

#endif
