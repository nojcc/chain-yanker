/* Models with bones. */
#ifndef GAME_MODEL_H
#define GAME_MODEL_H

#include "bindings/drawing.h"
#include "godhand/cModel.h"

/* Bits that more than one file needs: of a model's objFlags, a node's dispFlags, and a node's tag. */
enum { MODEL_ALL_LAYERS = 0x400, NODE_NO_LIGHT = 0x800000, NODE_TAG_OWN_COLOR = 0x20000000 };

/* What a model needs to be drawn in one frame. It has room for two of these, so that one stays while it's drawn. */
typedef struct ModelFrame {
    DrawLights lights;
    float bones[][16] __attribute__((aligned(16)));
} ModelFrame;

/* Makes a model's bones and meshes from its file. The textures are the model's own pack. Returns 0 if there's no room.
 */
int cModel_setupModel(void* object, char* script, char* textures, void* arena, int isPacked);

/* Makes the bones that a mesh lists. Returns 0 if there's no room. */
int func_00149C20(cModel* self, const cScrHeader* mesh);

/* Works out where a bone is from its parent. */
void func_001501D0(cParts* bone, int flags);

/* Mixes two matrices: the first where part is 0, the second where it's 1. */
void func_00156D70(void* to, void* from, void* last, float part);

/* Where a bone takes the vertices that are fixed to it. */
void* func_001503B8(void* bone, void* matrix);

#endif
