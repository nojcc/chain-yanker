/* The title screen: the logos, the title and its menu. */
#ifndef GAME_TITLE_H
#define GAME_TITLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cIDBase.h"

/* The items of the menu. */
enum { MENU_START, MENU_LOAD, MENU_OPTIONS };

/* The menu and the choice of a level each have three items. */
enum { ITEM_COUNT = 3 };

/* The parts of the title screen, and the steps of the title. */
enum { TITLE_WAIT, TITLE_LOGOS, TITLE_DEMO, TITLE_TITLE, TITLE_JUMP };
enum { STEP_INIT, STEP_PRESS_START, STEP_MENU, STEP_LEVEL, STEP_EXIT };

typedef struct Title {
    unsigned char state; /* TITLE_WAIT and so on */
    unsigned char step;
    unsigned char part; /* where it is in the step */
    int glow;           /* which pictures glow: GLOW_* */
    int counter;
    int mode; /* the menu's selection */
    int lastMode;
    int level;
    int lastLevel;
    unsigned char isSkipped; /* a button was pressed while a logo came up */
    unsigned char isFading;
    float angle; /* pictures glow with the sine of an angle, in degrees */
    float backAngle;
    float levelAngles[ITEM_COUNT];
    float modeAngles[ITEM_COUNT];
    float slide; /* how far the items move in a frame */
    int levelIds[ITEM_COUNT][3];
    cIDBaseObj layout;
    void* file;
} Title;

enum { GLOW_ALL = 1, GLOW_PRESSED = 2 };

/* The one title screen, for the tests. */
extern Title Game_Title;

/* Starts the title screen, which loads its layout. Returns 0, after logging why, if the
 * player's copy doesn't have its files. */
int Title_Start(void);

/* Goes on to the next frame, and queues its pictures. */
void Title_Move(void);

/* Frees what it loaded. */
void Title_Quit(void);

/* Whether the game would leave for the first level now. */
int Title_IsLeaving(void);

/* Goes back to the title, as when it came up after the logos. */
void Title_ShowAgain(void);

#ifdef __cplusplus
}
#endif

#endif
