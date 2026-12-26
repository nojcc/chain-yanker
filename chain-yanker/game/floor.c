/* What is solid in a room: floors and walls, as triangles and squares in a grid, and the search for the first one
 * between two places. The decompilation has no C yet for any of these functions but func_0012ED60, which it has in
 * C++. */
#include <stddef.h>

#include "bindings/system.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "godhand/cCollisionScroll.h"
#include "godhand/cCollisionSolid.h"
#include "godhand/cGrid.h"

/* One of the faces, at cGrid + 0x14. */
typedef struct Face {
    unsigned short corners[4];
    unsigned short normal;
    unsigned short ends; /* which corners have the lowest and highest x, y and z: 2 bits for each */
    unsigned short info;
    unsigned int flags;
} Face;
_Static_assert(sizeof(Face) == 0x14, "A face has 20 bytes");

enum { FACE_IS_SQUARE = 1, FACE_IS_OFF = 2, FACE_IS_CHECKED = 4 };

typedef struct Place {
    float x, y, z;
} Place;

/* The start of a cGrid, whose names the decompilation doesn't have yet. */
typedef struct GridLists {
    void* data;
    void* unk4;
    cCollFace* infos; /* what the surfaces are like */
    Place* corners;
    Place* normals;
    Face* faces;
} GridLists;

extern cCollisionScroll D_005CAE50;

float capVu0Length(float* vector);
int func_00135EC8(void* from, void* to, void* normal, void* corner, void* hit); /* where a line goes through a plane */
int HitProbe_probeHitPoint(void* from, void* to, void* corners, void* normal, float* hit);

static void Copy(cVec* to, const cVec* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static void Get(cVec* to, const Place* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
    to->w = 1.0f;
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

/* The direction from one place to another, as the vector unit works it out. */
static void Aim(cVec* result, const cVec* from, const cVec* to) {
    cVec way;
    Subtract(&way, to, from);
    sceVu0Normalize(&result->x, &way.x);
}

/* Whether a number that should be 0 or more is, except for what rounding does to it. */
static int IsAlmostZero(float value) {
    return value > -0.000001f && value < 0.000001f;
}

/* Whether a place in a triangle's plane is inside of it. */
int func_00136030(cVec* corners, cVec* place) {
    cVec ways[3], sides[3];
    float same;
    int i;
    for (i = 0; i < 3; i++) {
        Aim(&ways[i], place, &corners[i]);
    }
    sceVu0OuterProduct(&sides[0].x, &ways[1].x, &ways[2].x);
    sceVu0OuterProduct(&sides[1].x, &ways[2].x, &ways[0].x);
    same = sceVu0InnerProduct(&sides[0].x, &sides[1].x);
    if (same >= 0.0f) {
        sceVu0OuterProduct(&sides[2].x, &ways[0].x, &ways[1].x);
        same = sceVu0InnerProduct(&sides[0].x, &sides[2].x);
    }
    return same >= 0.0f || IsAlmostZero(same);
}

/* The same for a shape with four corners. */
int func_001361A0(cVec* corners, cVec* place) {
    cVec ways[4], along, down, normal, side;
    int i;
    Aim(&along, &corners[0], &corners[1]);
    Aim(&down, &corners[0], &corners[3]);
    sceVu0OuterProduct(&normal.x, &along.x, &down.x);
    for (i = 0; i < 4; i++) {
        Aim(&ways[i], place, &corners[i]);
    }
    for (i = 0; i < 4; i++) {
        float same;
        sceVu0OuterProduct(&side.x, &ways[i].x, &ways[(i + 1) % 4].x);
        same = sceVu0InnerProduct(&normal.x, &side.x);
        if (same < 0.0f) {
            return IsAlmostZero(same);
        }
    }
    return 1;
}

/* Where a line goes through the front of a triangle. */
int func_00136458(cVec* from, cVec* to, cVec* corners, cVec* hit) {
    cVec first, second, normal, way, place;
    Subtract(&first, &corners[1], &corners[0]);
    Subtract(&second, &corners[2], &corners[0]);
    sceVu0OuterProduct(&normal.x, &first.x, &second.x);
    Subtract(&way, to, from);
    if (sceVu0InnerProduct(&normal.x, &way.x) >= 0.0f || !func_00135EC8(from, to, &normal, corners, &place) ||
        !func_00136030(corners, &place)) {
        return 0;
    }
    if (hit != NULL) {
        Copy(hit, &place);
    }
    return 1;
}

/* Lists what a surface is like, for the caller. */
static void AddInfo(cGrid* self, cCollFace* info) {
    cCollFace** infos = (cCollFace**)self->hitFaces;
    if (infos == NULL) {
        return;
    }
    if (self->single) {
        infos[0] = info;
        self->hitCount = 1;
    } else if (self->room != 0) {
        infos[self->hitCount++] = info;
        self->room--;
    }
}

/* Checks the line against one face, and keeps the nearest that it goes through. */
void func_0012F750(cGrid* self, unsigned short number) {
    const GridLists* lists = (const GridLists*)self;
    Face* face = &lists->faces[number];
    cCollFace* info = &lists->infos[face->info];
    cVec normal, corners[4], low, high, hit;
    const unsigned int flags = face->flags;
    int i;
    if (flags & (FACE_IS_OFF | FACE_IS_CHECKED)) {
        return;
    }
    face->flags = flags | FACE_IS_CHECKED;
    if (info->attr & self->exclude) {
        return;
    }
    Get(&normal, &lists->normals[face->normal]);
    if (sceVu0InnerProduct(&self->dir.x, &normal.x) >= 0.0f) {
        return;
    }
#define END(which) lists->corners[face->corners[face->ends >> (which) * 2 & 3]]
    low.x = END(0).x;
    high.x = END(1).x;
    low.y = END(2).y;
    high.y = END(3).y;
    low.z = END(4).z;
    high.z = END(5).z;
#undef END
    Copy(&self->boxMin, &self->from);
    Copy(&self->boxMax, &self->to);
    func_00133948(self, &self->boxMin, &self->boxMax); /* sorts their coordinates */
    if (!func_00133408(self, &low.x, &high.x, &self->boxMin.x, &self->boxMax.x)) {
        return;
    }
    for (i = 0; i < (flags & FACE_IS_SQUARE ? 4 : 3); i++) {
        Get(&corners[i], &lists->corners[face->corners[i]]);
    }
    if (flags & FACE_IS_SQUARE ? !HitProbe_probeHitPoint(&self->from, &self->to, corners, &normal, &hit.x)
                               : !func_00136458(&self->from, &self->to, corners, &hit)) {
        return;
    }
    AddInfo(self, info);
    {
        const float x = self->from.x - hit.x, y = self->from.y - hit.y, z = self->from.z - hit.z;
        self->dist = x * x + y * y + z * z;
    }
    if (self->dist <= self->best) {
        Copy(&self->hitNormal, &normal);
        self->best = self->dist;
        Copy(&self->hitPos, &hit);
        if (self->single) {
            Copy(&self->to, &hit);
        }
    }
    self->hit = 1;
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

/* A place on the way from one to another. */
static void GoAlong(cVec* result, const cVec* from, const cVec* direction, float distance) {
    result->x = from->x + direction->x * distance;
    result->y = from->y + direction->y * distance;
    result->z = from->z + direction->z * distance;
    result->w = 1.0f;
}

/* Finds what is on the way from one place to another: the nearest one if `single`, and any otherwise. For the nearest,
 * the way is cut into parts of 8 units, which overlap a little. */
int ChkLine(void* from, void* to, void* hit, cVec* normal, int mask, int exclude, struct AK_HIT_INFO** infos,
            int maxFaces, int count, int ids, int idMax, int idCount, int single) {
    cVec way, direction, first, last;
    float length, step, start, end;
    if (!(unsigned char)single) {
        return func_0012ED60(&D_005CAE50, from, to, hit, normal, mask, exclude, infos, maxFaces, (unsigned int*)count,
                             (int*)ids, (unsigned int)idMax, (unsigned int*)idCount, 0);
    }
    Subtract(&way, to, from);
    length = capVu0Length(&way.x);
    SetUnit(&direction, &way);
    if (length == 0.0f) {
        return 0;
    }
    step = 8.0f / length;
    if (step > 1.0f) {
        step = 1.0f;
    } else if (step <= 0.0f) {
        return 0;
    }
    start = 0.0f;
    end = step;
    for (;;) {
        GoAlong(&first, from, &direction, length * start);
        GoAlong(&last, from, &direction, length * end);
        if (func_0012ED60(&D_005CAE50, &first, &last, hit, normal, mask, exclude, infos, maxFaces, (unsigned int*)count,
                          (int*)ids, (unsigned int)idMax, (unsigned int*)idCount, (unsigned char)single)) {
            return 1;
        }
        if (end >= 1.0f) {
            return 0;
        }
        start = start + step - step / 100.0f;
        end = start + step > 1.0f ? 1.0f : start + step;
    }
}
