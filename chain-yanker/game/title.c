/* The title screen, which the game has in a module of its own, dll/debugoptimize/r020.rel.
 * The port doesn't run that module's code. It reads a few of its values, from the player's
 * copy: what the layout is called, and where the items of the menus go.
 *
 * Numbers of pictures are ids of entries in the layout. */
#include "game/title.h"

#include "bindings/system.h"
#include "game/data.h"
#include "game/file_table.h"
#include "game/layout.h"
#include "game/outside.h"
#include "game/sound.h"
#include "godhand/cCoreSave.h"
#include "godhand/cDoor.h"
#include "godhand/cDvd.h"
#include "godhand/cScenario.h"
#include "godhand/cSubScr.h"
#include "godhand/cTaskManager.h"
#include "godhand/classFADE.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "ps2/libc.h"

/* The module, and where its values are in the file. A table has a row for each item, and
 * in it a number for each item that can be selected. */
static const char kModule[] = "dll/debugoptimize/r020.rel";
enum { NAME_AT = 15008, MODE_X_AT = 15472, MODE_SCALE_AT = 15512, LEVEL_X_AT = 15552, LEVEL_SCALE_AT = 15592 };

typedef struct ItemPlaces {
    int x[ITEM_COUNT][ITEM_COUNT];
    float scale[ITEM_COUNT][ITEM_COUNT];
} ItemPlaces;

static ItemPlaces sModePlaces, sLevelPlaces;
static char sLayoutName[GAME_TEXT_SIZE];

/* The slot of the id manager for the title's file, and the most it can have. */
enum { TITLE_RESOURCE = 2 };

/* The families of pictures: a picture and what hangs off it. */
enum { FAMILY_TITLE = 0, FAMILY_PRESS_START = 1, FAMILY_LEVELS = 2, FAMILY_MENU = 48 };

/* The logos. The second one has two textures, one after the other. */
enum { SECOND_LOGO = 16, FIRST_LOGO = 17, SECOND_LOGO_TEXTURE = 6, THIRD_LOGO_TEXTURE = 7 };

/* The items of the menu have three pictures each, from this one on: one that glows while
 * it's selected, one that is never shown, and one that slides. For a level, the first two
 * are both shown, and the second one glows. */
enum { MENU_ITEMS = 49, ITEM_PICTURES = 3 };
enum { FIRST_PICTURE, SECOND_PICTURE, MOVING };

/* Only for developers. */
enum { DEBUG_PICTURE = 10, FLAG_DEBUG = 0x800 };

/* Bits of the game work's flags. */
enum {
    FLAG_SELECT_LOAD = 0x4,
    FLAG_LOADED = 0x40,
    FLAG_LEAVING = 0x200,
    FLAG_FILES_READY = 0x400,
    FLAG_LOGOS_SHOWN = 0x800
};
#define FLAG_LAST_LEVEL_OPEN 0x200000 /* UNLOCKED */
#define FLAG_LOAD_SCREEN 0x40000000   /* flags5E8 */
#define FLAG_SUB_SCREEN 0x8000000     /* flags5E4 */
#define FLAG_TITLE 0x4000             /* flags5E4 */

/* What the title screen hides and stops: flags5D8 and flags5E0. */
#define STOPPED 0xF00C6000u
#define HIDDEN 0xFF800000u

/* The words of the game work that the decompilation's struct leaves unnamed. */
#define IS_TITLE (*(int*)&D_007474A0.pad00C[4])               /* 0x10 */
#define HELD (*(long long*)&D_007474A0.pad00C[0x178 - 0x00C]) /* 0x178 */
#define UNLOCKED (*(int*)&D_007474A0.pad588[0])               /* 0x588 */
#define FLAGS_5E8 (*(int*)&D_007474A0.pad5E8[0])              /* 0x5E8 */
#define CHECKPOINT_PLACE (*(char*)&D_007474A0.pad5A0[8])      /* 0x5A8 */

/* Bits of the words that PadRec_update makes. */
#define BIT_START 0x8000000000ll
#define BIT_CONFIRM 0x10000000ll
#define BIT_CANCEL 0x20000000ll
#define BIT_PREVIOUS 0x8000000ll
#define BIT_NEXT 0x4000000ll

#define BLACK 0xFF000000u
#define WHITE 0x80808080u
#define CLEAR 0u

enum { FADE_KIND = 10 }; /* in front of everything, and the last colour stays */
enum { FADE_ACTIVE = 1, FADE_ENDED = 4 };

/* Numbers of sounds. */
enum { BANK_SYSTEM = 0, BANK_ROOM = 2 };
enum {
    SOUND_LOGO = 45,
    SOUND_CANCEL = 350,
    SOUND_CONFIRM = 352,
    SOUND_MOVE = 353,
    SOUND_EXIT = 0,
    SOUND_LEVEL = 10,
    SOUND_LOAD = 15
};

Title Game_Title;

extern void* D_003C2648; /* the screen to load and save */
extern int D_00747A44;   /* the address of the table with the places where each room starts */

void Set_bg_mode(int mode, unsigned char r, unsigned char g, unsigned char b);
void* cRoomJump_getRecord(void* jump, unsigned short room, unsigned char place);
void cRoomJump_setNextPos(void* jump, unsigned short room, unsigned char place, float* found);
void cScenario_SetRoomExitFunc(cScenario* scenario, void (*function)(void*), void* argument);
void cScenario_beginRoomJump_2C4548(cScenario* scenario, unsigned short room, const cVec* place, float angle,
                                    unsigned char placeNumber, unsigned int fade, unsigned char isPlain);

static void Quit(void* owner);

static cIDBaseEnt* Entry(Title* title, int id) {
    return cIDBase_getIDWork(&title->layout, id);
}

static void Show(Title* title, int id, int isShown) {
    cIDBaseEnt* entry = Entry(title, id);
    if (isShown) {
        entry->flags &= ~IDENT_FLAG_HIDDEN;
    } else {
        entry->flags |= IDENT_FLAG_HIDDEN;
    }
}

static void ShowFamily(Title* title, int id, int isShown) {
    cIDBase_setDispFamily(&title->layout, id, isShown);
}

static void SetOpacity(Title* title, int id, int opacity) {
    Entry(title, id)->colorBase.c[3] = (unsigned char)opacity;
}

static void Glow(Title* title, int id, float angle, float most) {
    SetOpacity(title, id, (int)(capVu0Sin(angle * 0.0174533f) * most));
}

static void Play(int bank, int number) {
    cSnd_SeCall_2CB8A0(&D_005FEE00, bank, (short)number, -1, -1, 0, 0);
}

static void Fade(unsigned int from, unsigned int to, unsigned int frames) {
    classFADE_start(&D_00747470, 0, FADE_KIND, 0, from, to, frames);
}

static int IsFadeOver(void) {
    const int status = classFADE_status(&D_00747470);
    return (status & FADE_ACTIVE) && (status & FADE_ENDED);
}

static void GoTo(Title* title, int state, int step, int part) {
    title->state = (unsigned char)state;
    title->step = (unsigned char)step;
    title->part = (unsigned char)part;
}

static void GoToPart(Title* title, int part) {
    title->part = (unsigned char)part;
}

static int IsConfirmed(void) {
    return (D_007474A0.trg & (BIT_CONFIRM | BIT_START)) != 0;
}

/* Reads the values. Returns 0 if they can't be what the title screen needs. */
static int ReadModule(const char* data, int size) {
    int i, j;
    if (size < LEVEL_SCALE_AT + (int)sizeof(sLevelPlaces.scale)) {
        return 0;
    }
    memcpy(sLayoutName, data + NAME_AT, sizeof(sLayoutName));
    memcpy(sModePlaces.x, data + MODE_X_AT, sizeof(sModePlaces.x));
    memcpy(sModePlaces.scale, data + MODE_SCALE_AT, sizeof(sModePlaces.scale));
    memcpy(sLevelPlaces.x, data + LEVEL_X_AT, sizeof(sLevelPlaces.x));
    memcpy(sLevelPlaces.scale, data + LEVEL_SCALE_AT, sizeof(sLevelPlaces.scale));
    for (i = 0; i < GAME_TEXT_SIZE && sLayoutName[i] != '\0'; i++) {
        if (sLayoutName[i] <= ' ' || sLayoutName[i] > '~') {
            return 0;
        }
    }
    /* The path has to fit in a text too. */
    if (i == 0 || i > GAME_TEXT_SIZE / 2) {
        return 0;
    }
    for (i = 0; i < ITEM_COUNT; i++) {
        for (j = 0; j < ITEM_COUNT; j++) {
            const ItemPlaces* places;
            for (places = &sModePlaces;; places = &sLevelPlaces) {
                if (places->x[i][j] < -0x400 || places->x[i][j] > 0x400 || !(places->scale[i][j] > 0.0f) ||
                    !(places->scale[i][j] <= 8.0f)) {
                    return 0;
                }
                if (places == &sLevelPlaces) {
                    break;
                }
            }
        }
    }
    return 1;
}

static void* Load(const char* path, int* size) {
    void* data = NULL;
    FindEntryValue_1FF9C0(&D_00580D40, path, size);
    cDvd_CheckWait(&D_00583F20, cDvd_ReadAlloc(&D_00583F20, path, &data, &D_00754220, 0, 0, 0, 0));
    return data;
}

static void Free(void* data) {
    if (data != NULL) {
        cHeap_free(cHeap_ownerOf(data), data);
    }
}

static void HideRest(void) {
    D_007474A0.flags5D8 |= (int)STOPPED;
    D_007474A0.flags5E0 |= HIDDEN;
}

int Title_Start(void) {
    Title* title = &Game_Title;
    char path[0x80];
    int size, i;
    void* module = Load(kModule, &size);
    const int isRead = module != NULL && ReadModule(module, size);
    Free(module);
    if (!isRead) {
        Ps2_Log("The title screen can't be shown: %s isn't what the port expects", kModule);
        return 0;
    }
    Set_bg_mode(1, 0, 0, 0);
    memset(title, 0, sizeof(*title));
    cIDBase(&title->layout);
    D_007474A0.flags5E4 |= FLAG_TITLE;
    HideRest();
    IS_TITLE = 1;
    cIDManager_getLocalFileName(D_003C2388, path, sLayoutName, -1);
    title->file = Load(path, &size);
    if (title->file != NULL) {
        cIDManager_setIDData(*D_003C2384, TITLE_RESOURCE, title->file);
        cIDBase_initialize(&title->layout, TITLE_RESOURCE, 0);
    }
    if (title->layout.ent == NULL) {
        Ps2_Log("The title screen can't be shown: %s has no layout", path);
        Quit(title);
        return 0;
    }
    cScenario_SetRoomExitFunc(D_003C2F84, Quit, title);
    ShowFamily(title, FAMILY_TITLE, 0);
    ShowFamily(title, FAMILY_PRESS_START, 0);
    ShowFamily(title, FAMILY_LEVELS, 0);
    ShowFamily(title, FAMILY_MENU, 0);
    Show(title, SECOND_LOGO, 0);
    Show(title, FIRST_LOGO, 0);
    cCoreSave_gameInit(&D_00569B70);
    title->level = title->lastLevel = cCoreSave_getGameDifficulty(&D_00569B70);
    if (title->level < 0 || title->level >= ITEM_COUNT) {
        title->level = title->lastLevel = 1;
    }
    title->mode = title->lastMode = D_007474A0.flags & FLAG_SELECT_LOAD ? MENU_LOAD : MENU_START;
    for (i = 0; i < ITEM_PICTURES; i++) {
        title->levelIds[0][i] = 32 + i;
        title->levelIds[1][i] = 35 + i;
        title->levelIds[2][i] = (UNLOCKED & FLAG_LAST_LEVEL_OPEN ? 38 : 11) + i;
    }
    cSnd_BgmEventSet(&D_005FEE00, 0, 0, 0);
    if (D_007474A0.flags & FLAG_LOGOS_SHOWN) {
        GoTo(title, TITLE_WAIT, 0, 0);
    } else {
        GoTo(title, TITLE_LOGOS, 0, 0);
        D_007474A0.flags |= FLAG_LOGOS_SHOWN;
    }
    return 1;
}

/* Frees what it loaded. The game calls this when it leaves the room. */
static void Quit(void* owner) {
    Title* title = owner;
    D_007474A0.flags5E4 &= ~FLAG_TITLE;
    D_007474A0.flags5E0 &= ~HIDDEN | 0x2000000u; /* the original leaves this one set */
    IS_TITLE = 0;
    cIDBase_release(&title->layout);
    D_003C2388->pair[TITLE_RESOURCE].data = NULL;
    D_003C2388->pair[TITLE_RESOURCE].tex = NULL;
    Free(title->file);
    title->file = NULL;
}

/* A pause before the title, when the logos have been shown before. */
static void MoveWait(Title* title) {
    enum { FRAMES = 40 };
    if (title->step == 0) {
        title->counter = FRAMES;
        title->step = 1;
    }
    if (--title->counter < 0) {
        GoTo(title, TITLE_TITLE, STEP_INIT, 0);
    }
}

/* A logo fades in, stays for two seconds or until a button is pressed, and fades out. */
static void MoveLogos(Title* title) {
    enum { FRAMES = 121 };
    /* Each logo takes these steps, from its first one on. */
    enum { FADE_IN, WAIT_FOR_FADE, STAY, FADE_OUT };
    enum { START = 0, FIRST = 10, SECOND = 30, THIRD = 40 };
    const int logo = title->step / 10 * 10;
    if (D_007474A0.trg & (BIT_CONFIRM | BIT_START | BIT_CANCEL) && title->step % 10 == WAIT_FOR_FADE) {
        title->isSkipped = 1;
    }
    if (logo == START) {
        if (title->step == 0) {
            Fade(BLACK, BLACK, 1);
            title->step = 1;
        } else if (IsFadeOver()) {
            title->step = FIRST;
        }
        /* Nothing is shown before the screen is black. */
        if (title->step == 1) {
            return;
        }
    } else {
        switch (title->step - logo) {
        case FADE_IN:
            title->isSkipped = 0;
            Fade(logo == THIRD ? WHITE : BLACK, CLEAR, 15);
            Show(title, logo == FIRST ? FIRST_LOGO : SECOND_LOGO, 1);
            if (logo != FIRST) {
                Entry(title, SECOND_LOGO)->b8B = logo == SECOND ? SECOND_LOGO_TEXTURE : THIRD_LOGO_TEXTURE;
            }
            title->step++;
            break;
        case WAIT_FOR_FADE:
            if (IsFadeOver()) {
                if (logo == FIRST) {
                    Play(BANK_SYSTEM, SOUND_LOGO);
                }
                title->counter = 0;
                title->step++;
            }
            break;
        case STAY:
            /* It counts twice in a frame. */
            if (++title->counter < FRAMES) {
                title->counter++;
                if (title->counter < 2 ||
                    (!(D_007474A0.trg & (BIT_CONFIRM | BIT_START | BIT_CANCEL)) && !title->isSkipped)) {
                    break;
                }
            }
            if (logo == FIRST) {
                Fade(CLEAR, BLACK, 25);
            } else {
                Fade(CLEAR, WHITE, 15);
            }
            title->step++;
            break;
        case FADE_OUT:
            if (!IsFadeOver()) {
                break;
            }
            if (logo == FIRST) {
                Show(title, FIRST_LOGO, 0);
                title->step = SECOND;
            } else if (logo == SECOND) {
                title->step = THIRD;
            } else {
                Show(title, SECOND_LOGO, 0);
                GoTo(title, TITLE_TITLE, STEP_INIT, 0);
            }
            break;
        }
    }
    cIDBase_move(&title->layout);
    cIDBase_trans(&title->layout);
}

static void ShowDebugPicture(Title* title) {
    Show(title, DEBUG_PICTURE, (D_007474A0.debugFlags & FLAG_DEBUG) != 0);
}

static void HideGlows(Title* title) {
    static const int ids[] = {3, 4, 7, 8};
    int i;
    for (i = 0; i < 4; i++) {
        Show(title, ids[i], 0);
    }
}

static void InitTitle(Title* title) {
    if (title->part == 0) {
        title->counter = 0;
        title->angle = title->backAngle = 0.0f;
        ShowFamily(title, FAMILY_TITLE, 1);
        ShowFamily(title, FAMILY_PRESS_START, 1);
        HideGlows(title);
        SetOpacity(title, 5, 0xFF);
        SetOpacity(title, 6, 0xFF);
        ShowDebugPicture(title);
        cSnd_BgmEventStart(&D_005FEE00, 0, 0, 0);
        Fade(WHITE, CLEAR, 15);
        GoTo(title, title->state, STEP_PRESS_START, 0);
        title->glow = 0;
    }
}

static void PressStart(Title* title) {
    switch (title->part) {
    case 0:
        ShowFamily(title, FAMILY_TITLE, 1);
        ShowFamily(title, FAMILY_PRESS_START, 1);
        ShowFamily(title, FAMILY_LEVELS, 0);
        HideGlows(title);
        ShowDebugPicture(title);
        Entry(title, DEBUG_PICTURE)->layer = 0;
        Entry(title, 8)->layer = 0;
        Entry(title, 6)->layer = 0;
        Entry(title, 7)->layer = 0;
        title->glow |= GLOW_ALL;
        GoToPart(title, 1);
        /* fall through */
    case 1:
        if (HELD != 0) {
            title->counter = 0;
        }
        if (IsConfirmed()) {
            GoToPart(title, 2);
        }
        break;
    case 2:
        title->counter = 0;
        title->angle = 140.0f;
        Entry(title, 3)->posY = 150.0f;
        Show(title, 4, 1);
        Show(title, 5, 1);
        Show(title, 3, 0);
        Glow(title, 3, title->angle, 192.0f);
        title->glow = (title->glow & ~GLOW_ALL) | GLOW_PRESSED;
        Play(BANK_SYSTEM, SOUND_CONFIRM);
        GoToPart(title, 3);
        break;
    case 3:
        if (++title->counter >= 6) {
            title->angle = 140.0f;
            Show(title, 3, 1);
            Show(title, 4, 0);
            Show(title, 5, 0);
            GoToPart(title, 4);
        }
        break;
    case 4:
        Entry(title, 3)->posY -= 20.0f;
        title->angle += 15.0f;
        if (title->angle >= 180.0f) {
            title->angle = 0.0f;
            title->glow &= ~GLOW_PRESSED;
            ShowFamily(title, FAMILY_PRESS_START, 0);
            GoTo(title, title->state, STEP_MENU, 0);
        }
        break;
    }
}

/* A list of three items, which the menu and the choice of a level share. */
typedef struct List {
    int (*ids)[ITEM_PICTURES];
    float* angles;
    const ItemPlaces* places;
    int* selected;
    int* last;
    float speed;     /* how fast the selected item glows */
    int showsSecond; /* the second picture is shown too */
    int lockedItem;  /* one that doesn't glow, or -1 */
} List;

/* Puts the items where they go for this selection. */
static void PlaceItems(Title* title, const List* list) {
    int i, j;
    for (i = 0; i < ITEM_COUNT; i++) {
        list->angles[i] = 15.0f;
        for (j = 0; j < ITEM_PICTURES; j++) {
            cIDBaseEnt* entry = Entry(title, list->ids[i][j]);
            if (j == SECOND_PICTURE && !list->showsSecond) {
                continue;
            }
            entry->posX = (float)list->places->x[i][*list->selected];
            entry->sclX = list->places->scale[i][*list->selected];
        }
    }
}

static void ShowItem(Title* title, const List* list, int item, int isMoving) {
    Show(title, list->ids[item][FIRST_PICTURE], !isMoving);
    Show(title, list->ids[item][SECOND_PICTURE], !isMoving && list->showsSecond);
    Show(title, list->ids[item][MOVING], isMoving);
}

static void GlowItems(const List* list) {
    int i;
    for (i = 0; i < ITEM_COUNT; i++) {
        const int isSelected = i == *list->selected && i != list->lockedItem;
        list->angles[i] += isSelected ? list->speed : 1.0f;
        if (list->angles[i] > (isSelected ? 160.0f : 15.0f)) {
            list->angles[i] = 15.0f;
        }
    }
}

/* Selects another item if a button asks for it. */
static int Select(const List* list) {
    *list->last = *list->selected;
    if (D_007474A0.rep & BIT_PREVIOUS) {
        *list->selected = (*list->selected + ITEM_COUNT - 1) % ITEM_COUNT;
    } else if (D_007474A0.rep & BIT_NEXT) {
        *list->selected = (*list->selected + 1) % ITEM_COUNT;
    } else {
        return 0;
    }
    Play(BANK_SYSTEM, SOUND_MOVE);
    return 1;
}

static void StartSlide(Title* title, const List* list) {
    int i;
    for (i = 0; i < ITEM_COUNT; i++) {
        cIDBaseEnt* entry = Entry(title, list->ids[i][MOVING]);
        const int isLast = i == *list->last;
        ShowItem(title, list, i, 1);
        entry->colorBase.c[3] = isLast ? 80 : 48;
        entry->sclX = isLast ? 1.0f : 0.72f;
    }
    title->slide = Entry(title, list->ids[*list->selected][FIRST_PICTURE])->posX <
                           Entry(title, list->ids[*list->last][FIRST_PICTURE])->posX
                       ? 40.0f
                       : -40.0f;
}

/* The items slide, and the one that was selected grows. Then the new one is there, and
 * shrinks. Both return whether they're done. */
static int Slide(Title* title, const List* list) {
    cIDBaseEnt* last = Entry(title, list->ids[*list->last][MOVING]);
    int i;
    for (i = 0; i < ITEM_COUNT; i++) {
        if (i != *list->last) {
            Entry(title, list->ids[i][MOVING])->posX += title->slide;
        }
    }
    last->sclX += 0.15f;
    if (last->sclX <= 1.2f) {
        return 0;
    }
    PlaceItems(title, list);
    for (i = 0; i < ITEM_COUNT; i++) {
        ShowItem(title, list, i, i == *list->selected);
    }
    Entry(title, list->ids[*list->selected][MOVING])->sclX = 1.2f;
    return 1;
}

static int EndSlide(Title* title, const List* list) {
    cIDBaseEnt* selected = Entry(title, list->ids[*list->selected][MOVING]);
    int i;
    selected->sclX -= 0.15f;
    if (selected->sclX >= 1.0f) {
        return 0;
    }
    ShowItem(title, list, *list->selected, 0);
    for (i = 0; i < ITEM_COUNT; i++) {
        Entry(title, list->ids[i][MOVING])->sclX = 1.0f;
    }
    return 1;
}

static void HideItems(Title* title, const List* list, int withFirst) {
    int i;
    for (i = 0; i < ITEM_COUNT; i++) {
        if (withFirst) {
            Show(title, list->ids[i][FIRST_PICTURE], 0);
        }
        Show(title, list->ids[i][SECOND_PICTURE], 0);
        Show(title, list->ids[i][MOVING], 0);
    }
}

enum { ITEMS_INIT, ITEMS_SELECT, ITEMS_SLIDE, ITEMS_END_SLIDE, LEVEL_CHOSEN = 5 };
enum { MENU_START_ITEM = 10, MENU_LOAD_ITEM = 20, MENU_OPTIONS_ITEM = 30 };
enum { CONFIRM_AFTER = 4 }; /* frames */

static void InitItems(Title* title, const List* list, int family) {
    int i;
    PlaceItems(title, list);
    ShowFamily(title, family, 1);
    for (i = 0; i < ITEM_COUNT; i++) {
        list->angles[i] = 0.0f;
        ShowItem(title, list, i, 0);
    }
    title->counter = 0;
    GoToPart(title, ITEMS_SELECT);
}

static void MoveMenu(Title* title) {
    static int ids[ITEM_COUNT][ITEM_PICTURES] = {{49, 50, 51}, {52, 53, 54}, {55, 56, 57}};
    const List list = {ids, title->modeAngles, &sModePlaces, &title->mode, &title->lastMode, 3.0f, 0, -1};
    int i, done;
    switch (title->part) {
    case ITEMS_INIT:
        InitItems(title, &list, FAMILY_MENU);
        break;
    case ITEMS_SELECT:
        GlowItems(&list);
        if (Select(&list)) {
            StartSlide(title, &list);
            GoToPart(title, ITEMS_SLIDE);
        } else if (++title->counter >= CONFIRM_AFTER && IsConfirmed()) {
            static const int parts[ITEM_COUNT] = {MENU_START_ITEM, MENU_LOAD_ITEM, MENU_OPTIONS_ITEM};
            GoToPart(title, parts[title->mode]);
            Play(BANK_SYSTEM, SOUND_CONFIRM);
        } else if (D_007474A0.trg & BIT_CANCEL) {
            ShowFamily(title, FAMILY_MENU, 0);
            GoTo(title, title->state, STEP_PRESS_START, 0);
            Play(BANK_SYSTEM, SOUND_CANCEL);
        }
        break;
    case ITEMS_SLIDE:
        if (Slide(title, &list)) {
            GoToPart(title, ITEMS_END_SLIDE);
        }
        break;
    case ITEMS_END_SLIDE:
        if (EndSlide(title, &list)) {
            GoToPart(title, ITEMS_SELECT);
        }
        break;

    case MENU_START_ITEM:
        /* Every item stops glowing. */
        done = 0;
        for (i = 0; i < ITEM_COUNT; i++) {
            float* angle = &title->modeAngles[i];
            if (*angle > 90.0f) {
                *angle = *angle + 6.0f < 180.0f ? *angle + 6.0f : 180.0f;
                done += *angle == 180.0f;
            } else {
                *angle = *angle - 6.0f > 0.0f ? *angle - 6.0f : 0.0f;
                done += *angle == 0.0f;
            }
        }
        if (done == ITEM_COUNT) {
            title->counter = 0;
            GoToPart(title, MENU_START_ITEM + 1);
        }
        break;
    case MENU_START_ITEM + 1:
        if (++title->counter >= 3) {
            ShowFamily(title, FAMILY_MENU, 0);
            HideItems(title, &list, 1);
            GoTo(title, title->state, STEP_LEVEL, 0);
        }
        break;

    case MENU_LOAD_ITEM:
        Play(BANK_ROOM, SOUND_LOAD);
        Fade(CLEAR, BLACK, 30);
        GoToPart(title, MENU_LOAD_ITEM + 1);
        break;
    case MENU_LOAD_ITEM + 1:
        if (IsFadeOver()) {
            ShowFamily(title, FAMILY_TITLE, 0);
            ShowFamily(title, FAMILY_MENU, 0);
            GoToPart(title, MENU_LOAD_ITEM + 2);
        }
        break;
    case MENU_LOAD_ITEM + 2:
        cSaveLoad_openLoad(D_003C2648);
        GoToPart(title, MENU_LOAD_ITEM + 3);
        break;
    case MENU_LOAD_ITEM + 3:
        /* The port has no screen to load a game, so nothing is ever loaded. */
        if (!(FLAGS_5E8 & FLAG_LOAD_SCREEN)) {
            ShowFamily(title, FAMILY_TITLE, 1);
            ShowFamily(title, FAMILY_MENU, 1);
            Show(title, DEBUG_PICTURE, 0);
            HideItems(title, &list, 0);
            Fade(BLACK, CLEAR, 20);
            GoToPart(title, MENU_LOAD_ITEM + 4);
        }
        break;
    case MENU_LOAD_ITEM + 4:
        if (IsFadeOver()) {
            GoToPart(title, ITEMS_SELECT);
        }
        break;

    case MENU_OPTIONS_ITEM:
        Fade(CLEAR, BLACK, 15);
        GoToPart(title, MENU_OPTIONS_ITEM + 1);
        break;
    case MENU_OPTIONS_ITEM + 1:
        if (IsFadeOver()) {
            IS_TITLE = 0;
            cSubScr_SubScrOn(D_003BD930, 5, 0, 0);
            GoToPart(title, MENU_OPTIONS_ITEM + 2);
        }
        break;
    case MENU_OPTIONS_ITEM + 2:
        if (!(D_007474A0.flags5E4 & FLAG_SUB_SCREEN)) {
            IS_TITLE = 1;
            /* The screen with the options ends the fade in the original. */
            Fade(BLACK, CLEAR, 15);
            GoToPart(title, ITEMS_SELECT);
        }
        break;
    }
}

static void MoveLevels(Title* title) {
    const int isLastOpen = (UNLOCKED & FLAG_LAST_LEVEL_OPEN) != 0;
    const List list = {title->levelIds,
                       title->levelAngles,
                       &sLevelPlaces,
                       &title->level,
                       &title->lastLevel,
                       3.5f,
                       1,
                       isLastOpen ? -1 : ITEM_COUNT - 1};
    int i;
    switch (title->part) {
    case ITEMS_INIT:
        InitItems(title, &list, FAMILY_LEVELS);
        break;
    case ITEMS_SELECT:
        GlowItems(&list);
        if (Select(&list)) {
            StartSlide(title, &list);
            GoToPart(title, ITEMS_SLIDE);
        } else if (++title->counter >= CONFIRM_AFTER && IsConfirmed()) {
            if (title->level == list.lockedItem) {
                Play(BANK_SYSTEM, SOUND_CANCEL);
            } else {
                title->levelAngles[title->level] = 90.0f;
                title->counter = 0;
                GoToPart(title, LEVEL_CHOSEN);
            }
        } else if (D_007474A0.trg & BIT_CANCEL) {
            ShowFamily(title, FAMILY_LEVELS, 0);
            GoTo(title, title->state, STEP_MENU, 0);
            Play(BANK_SYSTEM, SOUND_CANCEL);
        }
        break;
    case ITEMS_SLIDE:
        if (Slide(title, &list)) {
            GoToPart(title, ITEMS_END_SLIDE);
        }
        break;
    case ITEMS_END_SLIDE:
        if (EndSlide(title, &list)) {
            GoToPart(title, ITEMS_SELECT);
        }
        break;
    case LEVEL_CHOSEN:
        if (++title->counter >= 6) {
            GoTo(title, title->state, STEP_EXIT, 0);
        }
        break;
    }
    /* The last level has other pictures while it's locked. */
    for (i = 0; i < ITEM_PICTURES; i++) {
        Show(title, (isLastOpen ? 11 : 38) + i, 0);
    }
}

static void ExitTitle(Title* title) {
    switch (title->part) {
    case 0:
        title->angle = 0.0f;
        title->backAngle = 90.0f;
        Show(title, 3, 0);
        Show(title, 8, 1);
        SetOpacity(title, 8, 0);
        Entry(title, 8)->layer = 1;
        Entry(title, 6)->layer = 1;
        Entry(title, 7)->layer = 1;
        Entry(title, DEBUG_PICTURE)->layer = (D_007474A0.debugFlags & FLAG_DEBUG) != 0;
        Play(BANK_ROOM, SOUND_EXIT);
        cSnd_BgmEventFade(&D_005FEE00, 0, 60.0f, 0.0f, -1.0f);
        GoToPart(title, 1);
        /* fall through */
    case 1:
        title->angle += 15.0f;
        if (title->angle >= 180.0f) {
            title->isFading = 0;
            title->angle = 0.0f;
            Show(title, 8, 0);
            Show(title, 7, 1);
            SetOpacity(title, 7, 0);
            Play(BANK_ROOM, SOUND_LEVEL + title->level);
            GoToPart(title, 2);
        }
        break;
    case 2:
        title->angle += 0.5f;
        if (title->angle >= 40.0f && !title->isFading) {
            Fade(CLEAR, BLACK, 37);
            title->isFading = 1;
        }
        if (title->angle >= 70.0f) {
            title->angle = 70.0f;
            GoToPart(title, 3);
        }
        break;
    case 3:
        if (IsFadeOver()) {
            D_007474A0.flags |= FLAG_LEAVING;
            ShowFamily(title, FAMILY_TITLE, 0);
            ShowFamily(title, FAMILY_PRESS_START, 0);
            ShowFamily(title, FAMILY_LEVELS, 0);
            Show(title, SECOND_LOGO, 0);
            Show(title, FIRST_LOGO, 0);
            GoTo(title, TITLE_JUMP, 0, 0);
        }
        break;
    }
}

static void MoveTitle(Title* title) {
    static const int glowingLevels[ITEM_COUNT] = {33, 36, 39};
    int i;
    switch (title->step) {
    case STEP_INIT:
        InitTitle(title);
        break;
    case STEP_PRESS_START:
        PressStart(title);
        break;
    case STEP_MENU:
        MoveMenu(title);
        break;
    case STEP_LEVEL:
        MoveLevels(title);
        break;
    case STEP_EXIT:
        ExitTitle(title);
        break;
    }

    if (title->glow & GLOW_ALL) {
        title->angle += 3.5f;
        if (title->angle > 160.0f) {
            title->angle = 20.0f;
        }
        Glow(title, 5, title->angle, 96.0f);
    } else if (title->glow & GLOW_PRESSED) {
        Glow(title, 4, title->angle, 192.0f);
    } else {
        SetOpacity(title, 4, 0xFF);
    }
    Glow(title, 8, title->angle, 96.0f);
    Glow(title, 3, title->angle, 192.0f);
    Glow(title, 7, title->angle, 160.0f);
    for (i = 0; i < ITEM_COUNT; i++) {
        Glow(title, glowingLevels[i], title->levelAngles[i], 128.0f);
        Glow(title, MENU_ITEMS + i * ITEM_PICTURES, title->modeAngles[i], 128.0f);
    }
    Glow(title, 12, title->levelAngles[2], 128.0f);
    if (title->step != STEP_EXIT) {
        title->backAngle += 2.0f;
        if (title->backAngle > 180.0f) {
            title->backAngle = 0.0f;
        }
    }
    Glow(title, 6, title->backAngle, 255.0f);
    cIDBase_move(&title->layout);
    cIDBase_trans(&title->layout);
}

/* Where a new game starts. */
enum { FIRST_ROOM = 0x100, FIRST_PLACE = 0 };

void Title_StartGame(int room, int number) {
    static cRoomJump jump;
    static cVec place;
    cCoreSave_setGameDifficulty(&D_00569B70, Game_Title.level);
    cCoreSave_gameInit(&D_00569B70);
    cRoomJump_setTblAddr(&jump, D_00747A44);
    if (cRoomJump_getRecord(&jump, (unsigned short)room, (unsigned char)number) == NULL) {
        Ps2_LogWarning("The game has no such place to start in this room, so it starts at 0, 0, 0");
    }
    cRoomJump_setNextPos(&jump, (unsigned short)room, (unsigned char)number, &place.x);
    CHECKPOINT_PLACE = (char)number;
    cScenario_beginRoomJump_2C4548(D_003C2F84, (unsigned short)room, &place, place.w, 1, 0, 1);
    GoTo(&Game_Title, TITLE_LEFT, 0, 0);
}

void Title_Move(void) {
    Title* title = &Game_Title;
    HideRest();
    switch (title->state) {
    case TITLE_WAIT:
        MoveWait(title);
        break;
    case TITLE_LOGOS:
        MoveLogos(title);
        break;
    case TITLE_TITLE:
        MoveTitle(title);
        break;
    case TITLE_JUMP:
        while (!(D_007474A0.flags & FLAG_FILES_READY)) {
            cTaskWork_sleep(D_00752C00.cur, 1);
        }
        Title_StartGame(FIRST_ROOM, FIRST_PLACE);
        break;
    default:
        break; /* the demo does nothing in the original either */
    }
}
