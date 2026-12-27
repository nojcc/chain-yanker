#include "game/scenery.h"

#include <stddef.h>

#include "bindings/drawing.h"
#include "bindings/system.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "game/draw.h"
#include "game/layout.h"
#include "game/pad.h"
#include "game/lights.h"
#include "game/model.h"
#include "game/room.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "godhand/mtx.h"
#include "godhand/sideCounter.h"
#include "ps2/libc.h"

/* Bits of a record's flags that the decompilation doesn't name, about what its pixels hide. */
enum {
    RECORD_PULSES_FAST = 0x40,
    RECORD_BLINKS = 0x80, /* it's either on or off, with nothing between */
    RECORD_TURNS_TEXTURE = 0x10000,
    RECORD_ONLY_SOLID = 0x20000,
    RECORD_TEXTURE_FOLLOWS_CAMERA = 0x80000,
    RECORD_IS_PAIRED = 0x400000,
    RECORD_HIDES_NOTHING = 0x4000,
    RECORD_SWINGS_U = 0x800,
    RECORD_SWINGS_V = 0x400,
    RECORD_ANY_OPACITY = 0x800000,
    RECORD_SOLID_HIDES = 0x8000000
};

/* Bits of a node's dispFlags, by how much fog it gets and what light. */
enum {
    NODE_ALWAYS = 0x2000, /* is drawn however far it is */
    NODE_FOG_1 = 0x20000,
    NODE_FOG_2 = 0x2,
    NODE_FOG_3 = 0x40000,
    NODE_FOG_4 = 0x10000000,
    NODE_NO_FOG = 0x200000
};

enum { TEX_FADES_FAR = 0x80000000u, TEX_FADES_NEAR = 0x40000000 };
enum { MODEL_ON_SCREEN = 0x80000, MODEL_SKIPPED = 0x8000, MODEL_NOT_YET_DRAWN = 0x200000, MODEL_SEE_THROUGH = 0x10 };

/* Bits of the game work's flags. */
enum { WORK_FAR_AWAY = 0x100000, WORK_ALL_VISIBLE = 0x20000000, WORK_NO_FOG = 0x1000 };

/* An object's bits[0], from its record */
enum { SCENERY_TURNS = 0x10000000, SCENERY_KEEPS_COLOR = 0x40000000 };

enum { OBJECT_HAS_FILE = 0x2000000, PLAYER = 0x100, HANGING_PIECES = 0x101 };

enum { LIST_SOLID = 1, LIST_SORTED = 2, SOLID_PRIORITY = 13, LAST_PRIORITY = 0x3FE };

#define TEXTURES (*(const void**)&((char*)&D_007474A0)[0x5FC]) /* the pack of the room's textures */

extern unsigned char D_003C3D18; /* the number for the next object */
extern struct cCamera* D_005CAFF0;
extern char D_005FEA60[];
extern int D_00466448[];

objScroll* CreateObj(int kind, int dataId);
cObj* func_00312E88(void); /* allocates one for scenery */
cModelNode* GetActiveState_149310(void);
int cBoundingBox(cBox* box);
void cBoundingBox__dtor(cBox* box, int mode);
void cModel_addMesh(cModel* self, cModelNode* node, cBox* box);
void cModel_calcParts(cModel* self);
void cParts_setRotationOrder(void* self, int order);
cModelNode* cModel_getMeshPtr(cModel* self, int n);
void func_00148F50(cModelNode* node, struct cMeshData** data, cBox* box); /* its box, from places in shorts */
void func_0031D2B8(int mesh, int unused);
void** cObjPtrArrayWrapper_pushBack(PtrVecRef* list, void* value);
int func_002C3190(char* layers, unsigned char layer); /* whether a layer is shown */
extern PtrVecRef D_00754C50;

cObj* AllocAndInitSystem_312F00(void); /* allocates one for the player */
cObj* ObjFactory_create101(void);      /* allocates one for the pieces that hang at the player's waist */
void cObj_setId(cObj* self, int id);
extern char D_00754220[];
extern void* D_00752C38[LOADED_FILE_COUNT];

/* A mesh that waits in one of the lists. A node has room for two of the original's packets, and this is in the one
 * for the frame. */
typedef struct QueuedMesh {
    Queued head;
    const void* mesh;
    const void* textures;
    DrawMeshStyle style;
} QueuedMesh;
_Static_assert(sizeof(QueuedMesh) <= sizeof(((cModelNode*)0)->packet[0]), "A mesh fits in a packet");

void Adjust_theta_vec(float* angles) {
    int i;
    for (i = 0; i < 3; i++) {
        angles[i] = Adjust_theta(angles[i]);
    }
}

static cObj* Allocate(int id) {
    switch (id) {
    case 0:
        return func_00312E88();
    case PLAYER:
        return AllocAndInitSystem_312F00();
    case HANGING_PIECES:
        return ObjFactory_create101();
    default:
        Ps2_LogWarning("The game asked for an object of a kind that the port doesn't have yet");
        return NULL;
    }
}

/* Makes an object, with its file. The port only has the kinds for scenery, 0, and the player. */
void* func_0030FE68(int id, int dataId) {
    cObj* object = Allocate(id);
    (void)dataId;
    if (object == NULL) {
        return NULL;
    }
    object->unk2FC = D_003C3D18++;
    cObj_setId(object, id);
    object->createId = (unsigned short)id;
    if (id != 0) {
        object->pack = D_00752C38[id - PLAYER]; /* the original looks in the list of files that levels use */
        object->arena = D_00754220;
        object->objFlags |= OBJECT_HAS_FILE;
        if (object->pack == NULL && id != PLAYER) { /* the game doesn't check for him */
            return NULL;
        }
    }
    return object;
}

/* Sets up a node for a mesh. The original also allocates packets for its triangles here, and fills them in. */
int cModelNode_setupAlloc(cModelNode* node, cMeshData* data, int b, int flags, int n, void* box, void* arena) {
    (void)n;
    (void)arena;
    node->unk400 = b;
    node->unk384 = 0;
    node->dispFlags = (unsigned int)flags;
    node->tag = 0;
    node->data = data;
    node->meshNum = (unsigned char)data->num;
    node->color[0] = node->color[1] = node->color[2] = node->alpha = 1.0f;
    node->uvScroll[0] = node->uvScroll[1] = 0.0f;
    Draw_PrepareMesh(data, b != 0 ? (const void*)b : TEXTURES);
    func_00148F50(node, &data, box);
    return 1;
}

/* Which of the vector unit's programs draws an object. The port has none of them. */
void func_00319CC0(void* self, int program) {
    (void)self;
    (void)program;
}

static void LogFlag(const SceneryRecord* record, int flags, const char* what) {
    if (record->flags & flags) {
        Room_LogMissing(what);
    }
}

/* Logs what a record asks for and the port doesn't draw. */
static void LogMissing(const objScroll* self, const SceneryRecord* record, const cMeshData* data) {
    LogFlag(record, RECORD_TURNS_TEXTURE, "textures that turn");
    LogFlag(record, RECORD_TEXTURE_FOLLOWS_CAMERA, "textures that follow the camera");
    LogFlag(record, RECORD_IS_PAIRED, "scenery in the list of func_0031D2B8");
    LogFlag(record, CMODEL_MESH_SPECIAL, "scenery for the special pass, such as water");
    LogFlag(record, CMODEL_MESH_FAR, "simpler scenery for what is far away");
    if (record->kinds >> 4 == 3 || record->kinds >> 4 > 6) {
        Room_LogMissing("scenery with a way of blending that isn't known");
    }
    if (data->num >= 2) {
        Room_LogMissing("scenery that bends");
    }
}

/* Makes one object from its record. */
void func_0031D3D0(const SceneryRecord* record, int mesh, int index, unsigned char isPacked) {
    const int flags = (isPacked ? 0x2000000 : 0) | 0x1000 | CMODEL_NODE_BACK;
    objScroll* self = CreateObj(0, 0xFFFF);
    cModelNode* node = self != NULL ? GetActiveState_149310() : NULL;
    cBox box;
    if (node == NULL) {
        Ps2_LogWarning("There's no room for a part of the scenery");
        return;
    }
    cBoundingBox(&box);
    cModelNode_setupAlloc(node, (cMeshData*)mesh, 0, flags, 1, &box, NULL);
    cModel_addMesh((cModel*)self, node, &box);
    node->info = (cMeshInfo*)record;
    self->set = (ScrollSet*)record;
    if (TEXTURES != NULL) {
        self->objFlags |= 0x400080;
    }
    if (record->flags & 0x400000) {
        func_0031D2B8(mesh, 0);
    }
    *(int*)&self->unk2F8[0] = index;
    *(unsigned char*)&self->unk2FD[0] = record->layer;
    self->objFlags |= MODEL_ALL_LAYERS;
    memcpy(&self->scale, record->scale, sizeof(record->scale));
    memcpy(&self->rot, record->rotation, sizeof(record->rotation));
    memcpy(self->pos, record->place, sizeof(record->place));
    Adjust_theta_vec(&self->rot.x);
    CVCALL_FN(self, SCENERY_START, int (*)(void*))(CVCALL_THIS(self, SCENERY_START));
    cModel_calcParts((cModel*)self);
    LogMissing(self, record, (const cMeshData*)mesh);
    if (self->bits[0] & 0x20000000) {
        cObjPtrArrayWrapper_pushBack(&D_00754C50, self);
    }
    cBoundingBox__dtor(&box, 2);
}

/* Moves a place in the texture by its speed, or lets it swing between -0.5 and 0.5. */
static float MoveTexture(float place, float step, int swings, int frame) {
    const float degree = 0.017453292f;
    if (swings) {
        return 0.5f * capVu0Cos(Adjust_theta((float)(frame % 3600) * degree * step));
    }
    place += step;
    if (step < 0.0f) {
        return place < -1.0f ? place + 1.0f : place;
    }
    return place > 1.0f ? place - 1.0f : place;
}

/* The meshes whose textures move. The original also has textures that turn. */
void func_00319970(objScroll* self) {
    const float rate = D_007474A0.timeScale * D_00754C38.unk10;
    const int flags = self->set->u.flags;
    cModelNode* node;
    if (self->uvSpeed[0] == 0.0f && self->uvSpeed[1] == 0.0f) {
        return;
    }
    for (node = self->meshHead; node != NULL; node = node->next) {
        node->uvScroll[0] =
            MoveTexture(node->uvScroll[0], self->uvSpeed[0] * rate, flags & RECORD_SWINGS_U, D_007474A0.frame);
        node->uvScroll[1] =
            MoveTexture(node->uvScroll[1], self->uvSpeed[1] * rate, flags & RECORD_SWINGS_V, D_007474A0.frame + 180);
    }
}

/* Turns a direction by three angles, in one of the orders that MtxInitRotVec has. func_00319520 calls it for the parts
 * of the scenery that face the camera or are lifted off the surface behind them. */
void VecRotVec(float* to, float* from, float* rotation, int order) {
    float matrix[16] __attribute__((aligned(16)));
    MtxInitRotVec(matrix, (const cVec*)rotation, (unsigned char)order);
    sceVu0ApplyMatrix(to, matrix, from);
}

/* Turns a part by its speed, an angle around each axis. */
static void Turn(objScroll* self) {
    const float rate = D_007474A0.timeScale * D_00754C38.unk10;
    self->rot.x += self->startRot.x * rate;
    self->rot.y += self->startRot.y * rate;
    self->rot.z += self->startRot.z * rate;
    Adjust_theta_vec(&self->rot.x);
    cParts_setRotationOrder(self, 4);
    if (!(self->objFlags & MODEL_NOT_YET_DRAWN)) {
        cModel_calcParts((cModel*)self);
    }
}

/* Lets a part's colour go up and down between black and as much of its own as the record says. */
static void Pulse(objScroll* self, const SceneryRecord* record) {
    const float pi = 3.1415927f;
    const float half = record->pulseSize / 255.0f * 0.5f;
    const float time = (float)(unsigned int)D_007474A0.frame * (record->flags & RECORD_PULSES_FAST ? 1.0f : 0.0625f);
    float part = record->pulseSpeed * 0.00390625f;
    part = capVu0Cos(Adjust_theta(((part + part) * pi - pi) * time)) * half + half;
    part = part < 0.0f ? 0.0f : part < 1.0f ? part : 1.0f;
    if (record->flags & RECORD_BLINKS) {
        part = part >= 0.5f ? 1.0f : 0.0f;
    }
    self->unk310.x = self->unk310.y = self->unk310.z = part;
}

/* Goes on with a part of the scenery. The original also makes the scenery darker during some attacks, and has a special
 * pass. */
void func_00318B58(objScroll* self) {
    const SceneryRecord* record = (const SceneryRecord*)self->set;
    memcpy(&self->tint, &self->unk310, 3 * sizeof(float));
    func_00319970(self);
    self->alphaA = 0xFF;
    if (self->bits[0] & SCENERY_TURNS) {
        Turn(self);
    }
    if (!(self->bits[0] & SCENERY_KEEPS_COLOR) && record->pulseSpeed != 0 && record->pulseSize != 0) {
        Pulse(self, record);
    }
}

/* The same for a mesh that bends. */
typedef struct QueuedBendingMesh {
    QueuedMesh mesh;
    const ModelFrame* frame;
    int boneCount;
} QueuedBendingMesh;
_Static_assert(sizeof(QueuedBendingMesh) <= sizeof(((cModelNode*)0)->packet[0]), "A mesh that bends fits too");

static void DrawQueuedMesh(const Queued* item) {
    const QueuedMesh* self = (const QueuedMesh*)item;
    Draw_Mesh(self->mesh, self->textures, &self->style);
}

static void DrawQueuedBendingMesh(const Queued* item) {
    const QueuedBendingMesh* self = (const QueuedBendingMesh*)item;
    Draw_BendingMesh(self->mesh.mesh, self->mesh.textures, &self->mesh.style, self->frame->bones[0], self->boneCount,
                     &self->frame->lights);
}

/* From a place in the mesh to one in the picture. The camera's matrix gives places as the PS2's graphics chip has them,
 * with the middle of the screen at 2048, and depths up to 65535. */
static void SetMatrix(float* matrix, const float* toWorld) {
    const float left = (float)(GS_WINDOW_CENTER - D_003C1180 / 2), top = (float)D_00586B80;
    float product[16] __attribute__((aligned(16)));
    int i;
    if (toWorld != NULL) {
        cMtxMulVu0(product, D_005CAFF0, (void*)toWorld);
    } else {
        memcpy(product, D_005CAFF0, sizeof(product));
    }
    for (i = 0; i < 16; i += 4) {
        matrix[i] = product[i] - left * product[i + 3];
        matrix[i + 1] = product[i + 1] - top * product[i + 3];
        matrix[i + 2] = product[i + 2] / 65535.0f;
        matrix[i + 3] = product[i + 3];
    }
}

/* What a pixel's opacity decides, from the record's flags. */
static void SetParts(DrawMeshStyle* style, int flags, float opacity) {
    const int limit = (int)(opacity * 128.0f) - 1;
    style->limit = limit > 0 ? limit : 0;
    style->parts = DRAW_SOLID_HIDES;
    if (flags & RECORD_SOLID_HIDES) {
        return;
    }
    if (flags & RECORD_ANY_OPACITY) {
        style->parts = DRAW_SOLID_ONLY;
        style->limit = 0;
    } else if (flags & RECORD_ONLY_SOLID) {
        style->parts = DRAW_SOLID_ONLY;
    } else if (flags & RECORD_HIDES_NOTHING) {
        style->parts = DRAW_NOTHING_HIDDEN;
    }
}

static void SetFog(DrawMeshStyle* style, unsigned int flags) {
    const cWorldLight* lights = &D_00604700;
    const unsigned char* color = NULL;
    if ((flags & NODE_NO_FOG) || (*(const int*)&D_00747A2C & WORK_NO_FOG)) {
        return;
    }
    if (flags & NODE_FOG_1) {
        color = lights->b60.b;
        style->fogStart = lights->f64;
        style->fogEnd = lights->f68;
    } else if (flags & NODE_FOG_2) {
        color = &lights->head.b[8];
        style->fogStart = lights->f10[2];
        style->fogEnd = lights->f10[3];
    } else if (flags & NODE_FOG_3) {
        color = &lights->head.b[12];
        style->fogStart = lights->f10[4];
        style->fogEnd = lights->f10[5];
    } else if (flags & NODE_FOG_4) {
        color = lights->b6C.b;
        style->fogStart = lights->f70;
        style->fogEnd = lights->f74;
    } else {
        style->fogColor = Lights_FogColor();
        style->fogStart = lights->fogNear;
        style->fogEnd = lights->fogFar;
        return;
    }
    style->fogColor = color[0] | (unsigned int)color[1] << 8 | (unsigned int)color[2] << 16;
}

/* The numbers that records have for blending. */
static int BlendOf(int kind) {
    switch (kind) {
    case 1:
        return DRAW_CONTRAST;
    case 2:
        return DRAW_BRIGHTEN;
    case 4:
        return DRAW_ADD_BEHIND;
    case 5:
        return DRAW_ADD;
    case 6:
        return DRAW_TAKE_AWAY;
    default:
        return DRAW_MIX;
    }
}

static void QueueNode(cModel* self, cModelNode* node, int priority) {
    const SceneryRecord* record = (const SceneryRecord*)node->info;
    QueuedMesh* item = (QueuedMesh*)node->packet[D_007474A0.frame & 1];
    const int isLit = !(node->dispFlags & NODE_NO_LIGHT);
    int i;
    memset(item, 0, sizeof(*item));
    item->head.draw = DrawQueuedMesh;
    item->mesh = node->data;
    item->textures = TEXTURES;
    SetMatrix(item->style.matrix, self->mtx);
    for (i = 0; i < 3; i++) {
        item->style.tint[i] = (&self->tint.x)[i] * node->color[i] * (isLit ? D_00604700.v30[i] : 1.0f);
    }
    item->style.tint[3] = cModel_alpha(self) * node->alpha * (isLit ? D_00604700.v30[3] : 1.0f);
    item->style.move[0] = node->uvScroll[0];
    item->style.move[1] = node->uvScroll[1];
    item->style.blend = BlendOf(record->kinds >> 4);
    SetParts(&item->style, record->flags, self->tint.w);
    SetFog(&item->style, node->dispFlags);
    if (self->drawKind != CMODEL_KIND_PER_NODE) {
        Game_Queue(&item->head, self->drawKind, (unsigned int)self->id);
    } else if (node->dispFlags & CMODEL_NODE_SORTED) {
        Game_Queue(&item->head, LIST_SORTED, (unsigned int)priority);
    } else {
        Game_Queue(&item->head, LIST_SOLID, SOLID_PRIORITY);
    }
}

void cModel_Tag_set_scr(cModel* self, int priority, int isFar) {
    cModelNode* node;
    for (node = self->meshHead; node != NULL; node = node->next) {
        const int isFarMesh = (node->info->flags & CMODEL_MESH_FAR) != 0;
        if (!(node->dispFlags & CMODEL_NODE_HIDE) && ((self->objFlags & MODEL_ALL_LAYERS) || isFar == isFarMesh)) {
            QueueNode(self, node, priority);
        }
    }
}

/* Works out where every bone of a model is for this frame, and how it's lit. */
static ModelFrame* PrepareFrame(cModel* self) {
    ModelFrame* frame = (ModelFrame*)self->partPacket[D_007474A0.frame & 1];
    cParts* bone;
    int i = 0;
    for (bone = self->next; bone != NULL; bone = bone->next) {
        func_001503B8(bone, frame->bones[i++]);
    }
    func_0014D828(self, &D_00604700, &frame->lights);
    return frame;
}

static void QueueBendingNode(cModel* self, cModelNode* node, const ModelFrame* frame, int priority) {
    QueuedBendingMesh* item = (QueuedBendingMesh*)node->packet[D_007474A0.frame & 1];
    DrawMeshStyle* style = &item->mesh.style;
    int i;
    memset(item, 0, sizeof(*item));
    item->mesh.head.draw = DrawQueuedBendingMesh;
    item->mesh.mesh = node->data;
    item->mesh.textures = (const void*)node->unk400;
    item->frame = frame;
    item->boneCount = self->partNum;
    SetMatrix(style->matrix, NULL);
    for (i = 0; i < 3; i++) {
        style->tint[i] = (&self->tint.x)[i] * node->color[i];
    }
    style->tint[3] = cModel_alpha(self) * node->alpha;
    style->move[0] = node->uvScroll[0];
    style->move[1] = node->uvScroll[1];
    style->blend = DRAW_MIX;
    SetParts(style, RECORD_SOLID_HIDES, cModel_alpha(self));
    SetFog(style, node->dispFlags);
    if (self->drawKind != CMODEL_KIND_PER_NODE) {
        Game_Queue(&item->mesh.head, self->drawKind, (unsigned int)self->id);
    } else if (node->dispFlags & CMODEL_NODE_SORTED) {
        Game_Queue(&item->mesh.head, LIST_SORTED, (unsigned int)priority);
    } else {
        Game_Queue(&item->mesh.head, LIST_SOLID, SOLID_PRIORITY);
    }
}

/* Queues the meshes of a model that bends. The decompilation has no C yet for this. */
void cModel_Tag_set_rate(cModel* self, int priority, int isFar) {
    const ModelFrame* frame = PrepareFrame(self);
    cModelNode* node;
    if (self->objFlags & MODEL_SEE_THROUGH) {
        Room_LogMissing("models that are see-through in one piece");
    }
    for (node = self->meshHead; node != NULL; node = node->next) {
        const int isFarMesh = (node->info->flags & CMODEL_MESH_FAR) != 0;
        if (!(node->dispFlags & CMODEL_NODE_HIDE) && ((self->objFlags & MODEL_ALL_LAYERS) || isFar == isFarMesh)) {
            if (node->dispFlags & (CMODEL_NODE_SPECIAL | NODE_NO_LIGHT) || node->tag & NODE_TAG_OWN_COLOR) {
                Room_LogMissing("models with a pass or light of their own");
            }
            QueueBendingNode(self, node, frame, priority);
        }
    }
}

/* How far a place is from the camera, in tenths. The original can divide it by a power of two, but never does. */
int func_0031A6B0(void* lists, void* place) {
    float result[4] __attribute__((aligned(16)));
    (void)lists;
    sceVu0ApplyMatrix(result, D_005CAFF0, place);
    return result[3] < 0.0f ? 0 : (int)(result[3] * 10.0f);
}

/* How much of it is left as it gets as far away as it's drawn at all, up to 255. */
static int FarOpacity(const cModel* self, int distance) {
    const int start = self->life - self->fadeLen;
    float left;
    if (distance <= start) {
        return 0xFF;
    }
    if (distance > self->life) {
        return 0;
    }
    left = (1.0f - (float)(distance - start) / (float)self->fadeLen) * 255.0f;
    return left < 0.0f ? 0 : (int)left;
}

/* The same as it gets close. */
static int NearOpacity(const cModel* self) {
    const float width = self->fadeIn < 2.0f ? self->fadeIn : 2.0f;
    float part = ((float)self->id / 10.0f - self->fadeIn) / width + 1.0f;
    part = part < 0.0f ? 0.0f : part < 1.0f ? part : 1.0f;
    return (int)(part * part * part * 255.0f);
}

/* Draws scenery, or a model with bones. */
void cModel_Trans(cModel* self) {
    cModelNode* node;
    int distance, isAlways;
    if (D_005CAFF0 == NULL) {
        return;
    }
    if (self->drawKind == CMODEL_KIND_PER_NODE) {
        self->id = (short)func_0031A6B0(D_00754C80, self->pos);
    }
    if (CVCALL_FN(self, SCENERY_IS_HIDDEN, int (*)(void*))(CVCALL_THIS(self, SCENERY_IS_HIDDEN))) {
        return;
    }
    distance = self->id + self->depthBias + 50;
    self->objFlags &= ~MODEL_NOT_YET_DRAWN;
    node = cModel_getMeshPtr(self, 0);
    if (node == NULL) {
        return;
    }
    isAlways = (node->dispFlags & NODE_ALWAYS) != 0;
    if (!isAlways) {
        if ((unsigned int)self->texFlags & TEX_FADES_FAR) {
            self->alphaB = (unsigned char)FarOpacity(self, distance);
        }
        if ((self->texFlags & TEX_FADES_NEAR) && self->fadeIn > 0.0f) {
            self->alphaC = (unsigned char)NearOpacity(self);
        }
    }
    if (D_007474A0.flags598 & WORK_FAR_AWAY) {
        self->alphaB = 0xFF;
    } else {
        if (!isAlways && distance < -50) {
            return;
        }
        if (distance <= 0) {
            distance = 1;
        }
        if (distance > self->life && !(D_007474A0.flags5E4 & WORK_ALL_VISIBLE)) {
            if (isAlways) {
                distance = self->life;
            } else if (self->alphaB == 0) {
                return;
            }
        }
        if (D_007474A0.flags5E4 & WORK_ALL_VISIBLE) {
            self->alphaB = 0xFF;
        }
    }
    if (distance > LAST_PRIORITY) {
        distance = LAST_PRIORITY;
    }
    /* These two are next to each other in every method table. */
    CVCALL_FN(self, node->data->num >= 2 ? MODEL_QUEUE : SCENERY_QUEUE, void (*)(void*, int, int))
    (CVCALL_THIS(self, node->data->num >= 2 ? MODEL_QUEUE : SCENERY_QUEUE), distance, self->lodDist < distance);
}

/* Draws every object. The original also removes the ones that were released, but nothing in the port releases one. */
void ObjTrans(void) {
    void** place;
    if (D_00754C30.v == NULL) {
        return;
    }
    for (place = D_00754C30.v->begin; place != D_00754C30.v->end; place++) {
        objScroll* self = *place;
        if (self->objFlags & MODEL_SKIPPED) {
            continue;
        }
        self->objFlags |= MODEL_NOT_YET_DRAWN;
        if (!(self->objFlags & MODEL_ON_SCREEN) && func_002C3190(D_005FEA60, *(unsigned char*)&self->unk2FD[0])) {
            CVCALL_FN(self, SCENERY_DRAW, void (*)(void*))(CVCALL_THIS(self, SCENERY_DRAW));
        }
    }
}
