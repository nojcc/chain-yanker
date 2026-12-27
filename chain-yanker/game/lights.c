#include "game/lights.h"

#include <stddef.h>

#include "bindings/drawing.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "godhand/cArea.h"
#include "godhand/cCamera.h"
#include "godhand/cGameObj.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "godhand/mtx.h"
#include "ps2/libc.h"

/* In a room's file, a setting is the start of a cWorldLightPreset, a table of fog for areas, and its lights. */
enum { PRESET_SIZE = 0x70, AREAS_SIZE = 0x104, MAX_LIGHTS = 0x100 };

/* Bits of the game work's flags that hold the lights as they are. */
enum { FLAG_LIGHTS_HELD = 0x4000, FLAG_LIGHTS_SET = 0x80000 };

enum { LIGHTS_KEEP_FOG = 0x10 }; /* a bit of cWorldLight's flags */

/* What a light's record says. */
enum { LIGHT_SAME_DIRECTION = 0, LIGHT_FROM_PLACE = 1, LIGHT_ALWAYS = 2, LIGHT_FREE = 0xFF };
enum {
    LIGHT_FOR_ONE = 0x40000, /* only for the object that is its key */
    LIGHT_FLICKERS = 0x100000,
    LIGHT_FOR_SHADOW = 0x200000,
    LIGHT_FOR_REFLECTION = 0x400000,
    LIGHT_BY_CAMERA = 0x1000000, /* its place turns with the camera, around the object */
    LIGHT_BY_AREA = 0x2000000,
    LIGHT_FOLLOWS = 0x4000000, /* its place is from the object's first bone */
    LIGHT_STRONGEST = 0x8000000
};

enum { LIGHTS_PER_MODEL = 3, NO_LIGHT = 0xFF, MODEL_WITHOUT_LIGHTS = 0x2 };

extern struct cCamera* D_005CAFF0;
extern float D_0041EA88; /* the strength of a light that always comes first */

cWorldLightRec* cWorldLight_Get_LightData(cWorldLight* self, int number);
int cWorldLight_Get_LightNum(cWorldLight* self);
cWorldLightExtra* cWorldLight_getExtra(cWorldLight* self, int number);
float cWorldLight_getTblValue(cWorldLight* self, int id);
float capVu0Sin(float angle);

const char* SearchData(const void* pack, const char* name, int number);
void Set_bg_mode(int mode, unsigned char red, unsigned char green, unsigned char blue);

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
        data += AREAS_SIZE + sizeof(count);
        self->preset[i].lightNum = count;
        if (count > 0) {
            const unsigned int size = (unsigned int)count * sizeof(cWorldLightRec);
            if (self->preset[i].lights == NULL) { /* func_002D73E0 frees them when the room ends */
                self->preset[i].lights = _MemoryAlloc(size, 0x10, &D_00754220);
            }
            if (self->preset[i].lights == NULL) {
                self->preset[i].lightNum = 0;
                return 0;
            }
            memcpy(self->preset[i].lights, data, size);
            data += size;
        }
    }
    return 1;
}

/* Which of the player's bones a light goes with. */
static int BoneOfPlayer(int number) {
    const cGameObj* player = (const cGameObj*)D_007474A0.playerObj;
    if (player == NULL || player->partNum == 0 || number < 0) {
        return 0;
    }
    return (int)player->children[number < player->partNum ? number : 0];
}

/* Takes a setting's lights, after the ones that the game itself has added. */
static void TakeLights(cWorldLight* self, const cWorldLightPreset* preset) {
    int kept = 0;
    int i;
    if (preset->lights == NULL) {
        return;
    }
    for (i = 0; i < self->lightNum; i++) {
        if (self->light[i].state != LIGHT_FREE && self->light[i].id != 0) {
            const cWorldLightRec light = self->light[i];
            self->light[i].state = LIGHT_FREE;
            self->light[kept++] = light;
        }
    }
    self->lightNum = kept;
    for (i = 0; i < preset->lightNum && self->lightNum < WORLDLIGHT_LIGHT_NUM; i++) {
        cWorldLightRec* light = &self->light[self->lightNum];
        *light = preset->lights[i];
        if (light->state == LIGHT_FREE) {
            continue;
        }
        if (light->owner[WORLDLIGHT_OWNER_USE] != 0 && (light->flags & LIGHT_FOLLOWS)) {
            light->v10[3] = 1.0f;
            light->key = BoneOfPlayer(light->owner[WORLDLIGHT_OWNER_IDX]);
        }
        self->lightNum++;
    }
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
    TakeLights(self, preset);
}

/* Where a light is for a model. */
static void PlaceOfLight(float* place, const cWorldLightRec* light, const cModel* model) {
    const cParts* bone = model->partNum != 0 ? (const cParts*)model->children[0] : NULL;
    memcpy(place, light->v10, sizeof(light->v10));
    if (!(light->flags & LIGHT_FOLLOWS) || bone == NULL) {
        return;
    }
    if (light->flags & LIGHT_BY_CAMERA) {
        float matrix[16] __attribute__((aligned(16)));
        int i;
        MtxInitRotVec(matrix, &D_005CAFF0->rot, 0);
        sceVu0ApplyMatrix(place, matrix, place);
        for (i = 0; i < 3; i++) {
            place[i] += bone->mtx[12 + i];
        }
    } else {
        sceVu0ApplyMatrix(place, (void*)bone->mtx, place);
    }
}

static float StrengthOfLight(const cWorldLightRec* light, const cModel* model, const float* place) {
    float strength = 0.0f;
    if (light->state == LIGHT_ALWAYS || (light->flags & LIGHT_STRONGEST)) {
        return D_0041EA88;
    }
    if (light->state == LIGHT_SAME_DIRECTION || light->state == LIGHT_FROM_PLACE) {
        const float x = model->pos->x - place[0], y = model->pos->y - place[1], z = model->pos->z - place[2];
        const float square = x * x + y * y + z * z;
        strength = 1.0f / (light->f40 * square + light->f44 * sqrtf(square)) + light->f48;
    }
    return strength;
}

/* The direction and colour that a light has for a model. The decompilation has no C yet for this. */
void func_0014DFD8(cModel* model, cWorldLightRec* light, cWorldLightExtra* extra, float* place, float* direction,
                   float* color, cWorldLight* lights, float strength) {
    float less = 0.0f, part = 1.0f;
    int i;
    if ((light->flags & LIGHT_FLICKERS) && extra != NULL) {
        float depth;
        memcpy(&depth, &extra->w[3], sizeof(depth));
        if (depth != 0.0f) {
            less = (capVu0Sin((float)extra->b[0] * 0.00390625f * 6.2831855f - 3.1415927f) * 0.5f + 0.5f) * depth;
        }
    }
    if (light->state > LIGHT_ALWAYS) {
        memset(direction, 0, 3 * sizeof(float));
        memset(color, 0, 3 * sizeof(float));
        return;
    }
    if (light->state == LIGHT_FROM_PLACE) {
        const float* to = &model->pos->x;
        float length;
        if ((light->flags & LIGHT_BY_CAMERA) && model->partNum != 0) {
            to = &((const cParts*)model->children[0])->mtx[12];
        }
        for (i = 0; i < 3; i++) {
            direction[i] = to[i] - place[i];
        }
        length = sqrtf(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
        for (i = 0; i < 3 && length > 0.0f; i++) {
            direction[i] *= 1.0f / length;
        }
    } else {
        memcpy(direction, light->v20, 3 * sizeof(float));
    }
    if (light->state != LIGHT_ALWAYS) {
        part = strength < 0.0f ? 0.0f : strength < 1.0f ? strength : 1.0f;
    }
    if (light->flags & LIGHT_BY_AREA) {
        part *= cWorldLight_getTblValue(lights, model->lightOwner);
    }
    for (i = 0; i < 3; i++) {
        color[i] = (light->v30[i] - less) * part;
    }
}

static int IsLightFor(const cWorldLightRec* light, const cModel* model) {
    if (light->owner[WORLDLIGHT_OWNER_USE] == 0 && light->owner[WORLDLIGHT_OWNER_IDX] != model->lightOwner) {
        return 0;
    }
    if (light->flags & LIGHT_FOR_ONE) {
        return light->key == (int)model;
    }
    /* The port has no reflections, and no shadows that a light throws. */
    return (light->flags & model->actorGroup) != 0 && !(light->flags & (LIGHT_FOR_REFLECTION | LIGHT_FOR_SHADOW));
}

/* Which of the chosen lights gives way to a stronger one: the last that is free, or the weakest. */
static int NextSlot(const cModel* model, const float* strengths, float* weakest, int slot) {
    int i;
    for (i = 0; i < LIGHTS_PER_MODEL; i++) {
        if (model->lightSlot[i] == NO_LIGHT || strengths[i] < *weakest) {
            *weakest = strengths[i];
            slot = i;
        }
    }
    return slot;
}

static float Part(float value) {
    return value < 0.0f ? 0.0f : value < 1.0f ? value : 1.0f;
}

/* Chooses the lights that shine on a model. The decompilation has no C yet for this. */
void func_0014D828(cModel* model, cWorldLight* self, DrawLights* result) {
    float strengths[LIGHTS_PER_MODEL] = {0.0f, 0.0f, 0.0f};
    float places[LIGHTS_PER_MODEL][4] __attribute__((aligned(16)));
    const int count = cWorldLight_Get_LightNum(self);
    float weakest = -1.0f;
    int slot = 0, used = 0;
    int i, j;
    memset(result, 0, sizeof(*result));
    for (i = 0; i < 3; i++) {
        result->everywhere[i] = Part(self->ambient[i]);
    }
    if (model->objFlags & MODEL_WITHOUT_LIGHTS) {
        return;
    }
    memset(model->lightSlot, NO_LIGHT, sizeof(model->lightSlot));
    for (i = 0; i < count; i++) {
        float place[4] __attribute__((aligned(16)));
        const cWorldLightRec* light = cWorldLight_Get_LightData(self, i);
        float strength;
        if (light->state == LIGHT_FREE) {
            break;
        }
        if (!IsLightFor(light, model)) {
            continue;
        }
        PlaceOfLight(place, light, model);
        strength = StrengthOfLight(light, model, place);
        if (strength > weakest) {
            strengths[slot] = strength;
            memcpy(places[slot], place, sizeof(place));
            model->lightSlot[slot] = (unsigned char)i;
            weakest = strength;
            slot = NextSlot(model, strengths, &weakest, slot);
        }
    }
    for (i = 0; i < LIGHTS_PER_MODEL; i++) {
        const int number = model->lightSlot[i];
        cWorldLightRec* light;
        if (number == NO_LIGHT) {
            continue;
        }
        light = cWorldLight_Get_LightData(self, number);
        func_0014DFD8(model, light, light->flags & LIGHT_FLICKERS ? cWorldLight_getExtra(self, number) : NULL,
                      places[i], result->directions[used], result->colors[used], self, strengths[i]);
        for (j = 0; j < 3; j++) {
            result->colors[used][j] = Part(result->colors[used][j]);
        }
        used++;
    }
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
    if (self->areaTbl == NULL || player == NULL) {
        return 0;
    }
    memcpy(place, &player->mtx[12], 3 * sizeof(float));
    place[1] += 0.5f;
    for (i = 0; i < self->areaTbl->num; i++) {
        const cWorldLightTblEnt* entry = &self->areaTbl->ent[i];
        if (cArea_HitCheck_1F83E8((cArea*)((char*)entry + SHAPE), place)) {
            return entry->id;
        }
    }
    return 0;
}

/* Brings the fog closer to the setting's, or to the one of the area that the player is in, and sets the colour of the
 * sky. The original also goes from one setting to another. */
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
