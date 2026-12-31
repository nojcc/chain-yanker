/* A structure that needs 40 bytes if a pointer takes 4, and 64 if it takes 8. */
#ifndef BOAT_H
#define BOAT_H

typedef struct Boat Boat;
typedef int (*BoatRule)(const Boat* boat, int value);

enum { LOG_COUNT = 2 };

struct Boat {
    Boat* next;
    const char* name;
    BoatRule rule;
    short length;
    struct {
        unsigned char isAway : 1;
        unsigned char deck : 3;
    } state;
    union {
        int weight;
        float load;
    };
    long long cargo;
    int *logs[LOG_COUNT];
};
typedef char Boat_cargo_check[(int)&((Boat *)0)->cargo == 24 ? 1 : -1];

typedef short Depth;

/* The system has a type with this name too, and it can be another one. */
typedef unsigned long long u_long;

/* What a buoy starts with. */
#define BUOY_FIELDS \
    const Boat *moored; \
    Depth depth, wave;

typedef struct Buoy {
    BUOY_FIELDS
    const void* mark;
} Buoy;

static __inline__ const char* Buoy_Mark(const Buoy* buoy) {
    return (const char*)buoy->mark;
}

typedef struct Point {
    float x, y;
} Point;

#endif
