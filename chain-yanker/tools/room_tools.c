#include "tools/room_tools.h"

#include <stddef.h>

#include "bindings/system.h"
#include "game/layout.h"
#include "game/pad.h"
#include "game/room.h"
#include "game/title.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"

enum { FLAG_FILES_READY = 0x400 }; /* the game work's flags: the startup has loaded all of its files */
enum { DEAD_ZONE = 24 };           /* of a stick, whose positions go up to 127 */

#define PI 3.1415927f
#define DEGREE (PI / 180.0f)
#define STEP 0.25f           /* how far the camera moves in a frame */
#define TURN (2.0f * DEGREE) /* and how far it turns */
#define MOST_TILT (89.0f * DEGREE)

typedef struct View {
    float x, y, z, turn, tilt;
} View;

static int sRoom = NO_ROOM, sPlace;
static int isLeaving, isOpen; /* on the way to that room, and there */
static int isFlying, isPlaced;
static View sStart, sView;
static int sViewRoom = NO_ROOM; /* the room that the view is for */

extern struct cCamera* D_005CAFF0;
int func_003A6C58(char* to, const char* format, ...); /* sprintf */

void RoomTools_OpenRoom(int room, int place) {
    sRoom = room;
    sPlace = place;
    isLeaving = isOpen = 0;
}

void RoomTools_UseFreeCamera(void) {
    isFlying = 1;
}

void RoomTools_PlaceCamera(float x, float y, float z, float turn, float tilt) {
    const View view = {x, y, z, turn * DEGREE, tilt * DEGREE};
    sStart = view;
    isFlying = isPlaced = 1;
}

static void GoToRoom(void) {
    GameWork* work = &D_007474A0;
    const int isRunning = D_005CAC90.state == GAME_RUN_ROOM;
    if (!isLeaving) {
        if (isRunning && work->room == ROOM_TITLE && (work->flags & FLAG_FILES_READY)) {
            isLeaving = 1;
            if (sRoom != ROOM_TITLE) {
                Title_StartGame(sRoom, sPlace);
            }
        }
        return;
    }
    if (D_005CAC90.state == GAME_STOPPED || (isRunning && work->room == sRoom)) {
        isOpen = 1;
        work->frame = 0;
    }
}

static float StickPart(int value) {
    return value > DEAD_ZONE || value < -DEAD_ZONE ? (float)value / 127.0f : 0.0f;
}

/* 1, 0 or -1, by which of two buttons is held. */
static float ButtonPart(const PadInput* pad, int more, int less) {
    return (float)(((pad->held & (unsigned int)more) != 0) - ((pad->held & (unsigned int)less) != 0));
}

static void ReadView(void) {
    const struct cCamera* camera = D_005CAFF0;
    const float x = camera->target.x - camera->eye.x, y = camera->target.y - camera->eye.y,
                z = camera->target.z - camera->eye.z;
    float along;
    sStart.x = camera->eye.x;
    sStart.y = camera->eye.y;
    sStart.z = camera->eye.z;
    sStart.turn = capVu0Atan2(x, z);
    along = x * capVu0Sin(sStart.turn) + z * capVu0Cos(sStart.turn);
    sStart.tilt = capVu0Atan2(y, along);
}

static void Fly(void) {
    const PadInput* pad = (const PadInput*)&D_007474A0;
    const float speed = STEP * (pad->held & HELD_R2 ? 4.0f : 1.0f) * (pad->held & HELD_L2 ? 0.25f : 1.0f);
    const float forward = StickPart(pad->leftY) * speed, right = StickPart(pad->leftX) * speed;
    float sine, cosine, level;
    sView.turn = Adjust_theta(sView.turn - (StickPart(pad->rightX) + ButtonPart(pad, HELD_RIGHT, HELD_LEFT)) * TURN);
    sView.tilt += (StickPart(pad->rightY) + ButtonPart(pad, HELD_UP, HELD_DOWN)) * TURN;
    sView.tilt = sView.tilt > MOST_TILT ? MOST_TILT : sView.tilt < -MOST_TILT ? -MOST_TILT : sView.tilt;
    sine = capVu0Sin(sView.turn);
    cosine = capVu0Cos(sView.turn);
    level = capVu0Cos(sView.tilt);
    sView.x += forward * level * sine - right * cosine;
    sView.y += forward * capVu0Sin(sView.tilt) + ButtonPart(pad, HELD_R1, HELD_L1) * speed;
    sView.z += forward * level * cosine + right * sine;
    if (pad->pressed & HELD_START) {
        sView = sStart;
    }
    if (pad->pressed & HELD_SELECT) {
        char text[0x100];
        func_003A6C58(text, "--room %03x --camera %.2f,%.2f,%.2f,%.1f,%.1f", D_007474A0.room, (double)sView.x,
                      (double)sView.y, (double)sView.z, (double)(sView.turn / DEGREE), (double)(sView.tilt / DEGREE));
        Ps2_Log("The camera is at %s", text);
    }
}

static void MoveCamera(void) {
    struct cCamera* camera = D_005CAFF0;
    float level;
    if (D_005CAC90.state != GAME_RUN_ROOM || D_007474A0.room == ROOM_TITLE || camera == NULL) {
        sViewRoom = NO_ROOM;
        return;
    }
    if (sViewRoom != D_007474A0.room) {
        sViewRoom = D_007474A0.room;
        if (!isPlaced) {
            ReadView();
        }
        sView = sStart;
    }
    Fly();
    level = capVu0Cos(sView.tilt);
    camera->eye.x = sView.x;
    camera->eye.y = sView.y;
    camera->eye.z = sView.z;
    camera->target.x = sView.x + level * capVu0Sin(sView.turn);
    camera->target.y = sView.y + capVu0Sin(sView.tilt);
    camera->target.z = sView.z + level * capVu0Cos(sView.turn);
}

int RoomTools_Step(void) {
    if (sRoom != NO_ROOM && !isOpen) {
        GoToRoom();
    }
    if (isFlying) {
        MoveCamera();
    }
    return sRoom == NO_ROOM || isOpen;
}
