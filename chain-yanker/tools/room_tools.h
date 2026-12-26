/* Tools for looking at rooms: one opens any room, and one flies the camera. The game has neither. They work on the
 * game's state between its frames, and nothing in game/ calls them. Call them after Ps2_AddTranslatedCode. */
#ifndef TOOLS_ROOM_TOOLS_H
#define TOOLS_ROOM_TOOLS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Goes to a room as soon as the game can, in place of the title screen: the number from the name of its file, and which
 * of its places to start at. Call it before Game_Start. */
void RoomTools_OpenRoom(int room, int place);

/* Lets the first pad fly the camera in every room but the title screen. */
void RoomTools_UseFreeCamera(void);

/* The same, and puts the camera at a place when a room opens. The angles are in degrees: turn is 0 along z and grows
 * towards x, and tilt grows upwards. */
void RoomTools_PlaceCamera(float x, float y, float z, float turn, float tilt);

/* Call it before each Game_RunFrame. Returns 0 until the room that RoomTools_OpenRoom asked for is open, or can't be
 * opened. The game counts its frames from there, so that everything that moves is at the same point in every run. */
int RoomTools_Step(void);

#ifdef __cplusplus
}
#endif

#endif
