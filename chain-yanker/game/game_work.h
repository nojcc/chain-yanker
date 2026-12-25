/* The game work, the block of state that most of the game shares, and the names
 * that the decompilation has for words inside it.
 *
 * On the PS2 such a word is at a fixed address, so it can have a symbol of its
 * own. Here it's a field, so its name is a macro that calls a function to get its
 * address. The parentheses make a file's own declaration work too:
 *     extern int D_00747A24;  becomes  extern int (*Game_Flags());
 * which declares that function, with the type that the file uses. */
#ifndef GAME_GAME_WORK_H
#define GAME_GAME_WORK_H

#define D_007476B0 (*Game_Frame())
#define D_00747A04 (*Game_FrameShift())
#define D_00747A0C (*Game_Language())
#define D_00747A24 (*Game_Flags())
#define D_00747A2C (*Game_Sys())
#define D_00747A34 (*Game_DebugFlags())
#define D_00747A50 (*Game_Room())
#define D_00747A78 (*Game_Flags5D8())
#define D_00747A84 (*Game_Flags5E4())

/* A field that the decompilation has as a word but holds a pointer: 0x5A4. */
extern void* Game_RoomJumpTable;

/* The registers for the two pictures that take turns: 0x220. */
#ifdef __cplusplus
extern "C"
#endif
    void*
    Game_DisplayBuffers(void);

/* For files that see the game work as bytes. */
int Game_IsPal(void);
int* Game_Language(void);

#endif
