/* Goes through the cells of the grid that has a room's floors and walls, along a line. The decompilation has this
 * function in C++, which the translator can't read, so it's written again in C. */
#include <stddef.h>

#include "bindings/system.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "godhand/cCollisionScroll.h"
#include "godhand/cCollisionSolid.h"
#include "godhand/cGrid.h"

/* The start of a cGrid, whose names the decompilation doesn't have yet. */
typedef struct GridLists {
    void* data;
    void* unk4;
    cCollFace* infos; /* what the surfaces are like */
    void* corners;
    void* normals;
    void* faces;
} GridLists;

extern cCollisionScroll D_005CAE50;

float capVu0Length(float* vector);
void func_0012F750(cGrid* self, unsigned short number); /* checks one face */

static void Copy(cVec* to, const cVec* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static void Subtract(cVec* result, const cVec* a, const cVec* b) {
    result->x = a->x - b->x;
    result->y = a->y - b->y;
    result->z = a->z - b->z;
    result->w = 1.0f;
}

/* Its direction, or 0 if it has none. */
static void SetUnit(cVec* result, cVec* from) {
    const float length = capVu0Length(&from->x);
    const float scale = length > 0.0f ? 1.0f / length : 0.0f;
    result->x = from->x * scale;
    result->y = from->y * scale;
    result->z = from->z * scale;
    result->w = 1.0f;
}

/* Checks a number of faces, from a cell's list. */
static const unsigned short* CheckFaces(cGrid* self, const unsigned short* faces, int count) {
    while (count-- > 0) {
        func_0012F750(self, *faces++);
    }
    return faces;
}

static void CheckCell(cGrid* self, const cGridCell* cell) {
    const unsigned short* faces = &self->index[cell->first];
    int kind;
    if (cell->first == 0xFFFFFFFF) {
        return;
    }
    for (kind = 0; kind < 3; kind++) {
        if (self->mask & 1 << kind) {
            CheckFaces(self, faces, cell->count[kind]);
        }
        faces += cell->count[kind];
    }
}

int func_0012ED60(struct cCollisionScroll* room, cVec* from, cVec* to, cVec* hit, cVec* normal, int mask, int exclude,
                  void* hitFaces, int maxFaces, unsigned int* count, int* ids, unsigned int idMax,
                  unsigned int* idCount, unsigned char single) {
    cGrid* self = (cGrid*)room;
    cVec way;
    float x, y, z;
    int row, column, layer;
    if (((const GridLists*)self)->data == NULL) {
        return 0;
    }
    Copy(&self->from, from);
    Copy(&self->segFrom, from);
    Copy(&self->to, to);
    Copy(&self->segTo, to);
    Subtract(&way, &self->segTo, &self->segFrom);
    SetUnit(&way, &way);
    Copy(&self->dir, &way);
    self->mask = mask;
    x = from->x - to->x;
    y = from->y - to->y;
    z = from->z - to->z;
    self->dist = self->best = x * x + y * y + z * z;
    self->hitFaces = hitFaces;
    self->single = single;
    self->exclude = exclude;
    self->hitCount = 0;
    self->hit = 0;
    self->room = maxFaces;
    if (!func_0012F288(self, &self->segFrom, &self->segTo)) {
        return 0;
    }
    /* Forgets which faces were checked. */
    func_0012F4C8((char*)self, self->lo[0], self->hi[0], self->lo[1], self->hi[1], self->lo[2], self->hi[2], mask);
    for (layer = self->lo[0]; layer <= self->hi[0]; layer++) {
        for (row = self->lo[1]; row <= self->hi[1]; row++) {
            for (column = self->lo[2]; column <= self->hi[2]; column++) {
                CheckCell(self, &self->cells[((unsigned int)layer * self->num[1] + (unsigned int)row) * self->num[2] +
                                             (unsigned int)column]);
            }
        }
    }
    func_00130700(self, ids, idMax, idCount);
    if (!self->hit) {
        return 0;
    }
    if (hit != NULL) {
        Copy(hit, &self->hitPos);
    }
    if (normal != NULL) {
        SetUnit(&way, &self->hitNormal);
        Copy(normal, &way);
    }
    if (count != NULL) {
        *count = self->hitCount;
    }
    return self->hit;
}
