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

typedef struct Point {
    float x, y;
} Point;

#endif
