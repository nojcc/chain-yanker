#include "game/lights.h"

#include <stddef.h>

#include "game/data.h"
#include "godhand/cArea.h"
#include "godhand/cCamera.h"
#include "godhand/cGameObj.h"
#include "godhand/gameWork.h"
#include "ps2/libc.h"

/* In a room's file, a setting is the start of a cWorldLightPreset, a table of fog for areas, and its lights. */
enum { PRESET_SIZE = 0x70, AREAS_SIZE = 0x104, MAX_LIGHTS = 0x100 };

/* Bits of the game work's flags that hold the lights as they are. */
enum { FLAG_LIGHTS_HELD = 0x4000, FLAG_LIGHTS_SET = 0x80000 };

enum { LIGHTS_KEEP_FOG = 0x10 }; /* a bit of cWorldLight's flags */

extern struct cCamera* D_005CAFF0;

const char* SearchData(const void* pack, const char* name, int number);
void Set_bg_mode(int mode, unsigned char red, unsigned char green, unsigned char blue);

/* The original also takes the lights that shine from a place. */
int LightData_Load(cWorldLightBlob4* header) {
    cWorldLight* self = (cWorldLight*)((char*)header - offsetof(cWorldLight, lightDataHdr));
    const char* data = SearchData(D_007474A0.pack, D_0044D248, 0);
    int i;
    self->areaTbl = NULL; /* the last room's. The original only replaces it in a room that has areas */
    if (data == NULL || strcmp(data, D_0044D250) == 0) {
        return 0;
    }
    memcpy(header, data, sizeof(*header));
    if (strncmp(data, D_0044D258, sizeof(*header)) != 0) {
        return 0;
    }
    data += sizeof(*header);
    for (i = 0; i < WORLDLIGHT_PRESET_NUM; i++) {
        int count;
        memcpy(&self->preset[i], data, PRESET_SIZE);
        data += PRESET_SIZE;
        self->slot[i] = (cWorldLightSlot*)data;
        memcpy(&count, data + AREAS_SIZE, sizeof(count));
        if (count < 0 || count > MAX_LIGHTS) {
            return 0;
        }
        self->preset[i].lightNum = 0;
        data += AREAS_SIZE + sizeof(count) + count * sizeof(cWorldLightRec);
    }
    return 1;
}

void cWorldLight_Light_curent_set(cWorldLight* self, int number) {
    const cWorldLightPreset* preset = &self->preset[number];
    self->unk16288 = number;
    memcpy(self->v30, preset->v30, sizeof(preset->v30));
    memcpy(self->ambient, preset->ambient, sizeof(preset->ambient));
    self->head = preset->head;
    memcpy(self->f10, preset->f10, sizeof(self->f10));
    self->b60 = preset->b60;
    self->f64 = preset->f64;
    self->f68 = preset->f68;
    self->b6C = preset->b6C;
    self->f70 = preset->f70;
    self->f74 = preset->f74;
}

static float Approach(float value, float target) {
    return value * 0.96f + target * 0.04f;
}

/* The number of the area that something is in, or 0. The original goes by the player. The port goes by the camera
 * while there's no player. */
static int FindArea(const cWorldLight* self) {
    enum { SHAPE = 0x20 }; /* where an entry has its cArea */
    const cGameObj* player = (const cGameObj*)D_007474A0.playerObj;
    float place[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
    unsigned int i;
    if (self->areaTbl == NULL) {
        return 0;
    }
    if (player != NULL) {
        memcpy(place, &player->mtx[12], 3 * sizeof(float));
        place[1] += 0.5f;
    } else if (D_005CAFF0 != NULL) {
        memcpy(place, &D_005CAFF0->eye, 3 * sizeof(float));
    } else {
        return 0;
    }
    for (i = 0; i < self->areaTbl->num; i++) {
        const cWorldLightTblEnt* entry = &self->areaTbl->ent[i];
        if (cArea_HitCheck_1F83E8((cArea*)((char*)entry + SHAPE), place)) {
            return entry->id;
        }
    }
    return 0;
}

/* Brings the fog closer to the setting's, or to the one of the area that the player is in, and sets the colour of the
 * sky. The original also goes from one setting to another, and chooses the lights for each object. */
void cWorldLight_Move(cWorldLight* self) {
    int i;
    if ((D_007474A0.flags5D8 & FLAG_LIGHTS_HELD) || (D_007474A0.flags5E0 & FLAG_LIGHTS_SET)) {
        return;
    }
    self->areaId = FindArea(self);
    if (!(self->flags & LIGHTS_KEEP_FOG)) {
        const cWorldLightSlotEnt* area = cWorldLight_getAreaFog(self);
        const unsigned char* color = area != NULL ? area->color : &self->head.b[4];
        self->fogNear = Approach(self->fogNear, area != NULL ? area->fogNear : self->f10[0]);
        self->fogFar = Approach(self->fogFar, area != NULL ? area->fogFar : self->f10[1]);
        for (i = 0; i < 3; i++) {
            self->fogColor[i] = Approach(self->fogColor[i], (float)color[i]);
        }
    }
    Set_bg_mode(1, self->head.b[0], self->head.b[1], self->head.b[2]);
}

unsigned int Lights_FogColor(void) {
    unsigned int color = 0;
    int i;
    for (i = 0; i < 3; i++) {
        const float part = D_00604700.fogColor[i];
        color |= (part < 0.0f ? 0 : (unsigned int)(int)part & 0xFF) << (i * 8);
    }
    return color;
}
