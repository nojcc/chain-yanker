/* Uses pointers in every way that scripts/translate.py knows. ../translate_test.cpp has the results, worked out by hand. */
#include "harbour.h"

#include <stdarg.h>
#include <stddef.h>

#include "functions.h"

int Harbour_Visits = 3;

/* A list. */

Boat* Harbour_Arrive(Boat* boat) {
    Boat* const before = gFirst;
    boat->next = before;
    gFirst = boat;
    if (!gLast) gLast = boat;
    return before;
}

int Harbour_Count(void) {
    const Boat* boat;
    int count = 0;
    for (boat = gFirst; boat; boat = boat->next) {
        count++;
    }
    return count;
}

/* Moving through arrays. */

int Harbour_SumLengths(const Boat* boats, int count) {
    const Boat *boat = boats, *const end = boats + count;
    int sum = 0;
    while (boat != end) sum += boat++->length;
    return sum;
}

int Harbour_Walk(int* numbers) {
    int *p = numbers, **place = &p;
    int digits = 0;
    unsigned int back = 0;
#define NEXT(value) (digits = digits * 10 + (value))
    NEXT(*p++);
    NEXT(*++p);
    NEXT(*p--);
    NEXT(*--p);
    p += 5;
    NEXT(*p);
    p -= 2;
    NEXT(p[-1]);
    NEXT(p[back - 1]); /* the index 0xFFFFFFFF */
    NEXT(1 [p]);
    (*place)++;
    NEXT(*(2 + p) - *(p - 2));
    return digits * 10 + (int)(&p[3] - numbers);
}

int Harbour_IsBetween(const Boat* boat, const Boat* first, const Boat* last) {
    return boat && first <= boat && boat < last ? (int)(boat - first) : -1;
}

/* Texts, and variables with values. */

static const char* const kKinds[] = {"ferry", "tug", "ferry"};

const char* Harbour_Kind(int kind) {
    if (kind >= (int)(sizeof(kKinds) / sizeof(kKinds[0]))) {
        return "unknown";
    }
    return kind < 0 ? NULL : kKinds[kind];
}

int Harbour_Spell(void) {
    char word[8] = "boat";
    char* end = word;
    while (*end) end++;
    end[-1] = 'r';
    *end++ = 'd';
    return CountLetters(word) * 1000 + (int)(FindLetter(word, 'r') - word) * 100 + "tug"[1] - 'a';
}

int Harbour_Ticket(void) {
    static int ticket = 100;
    static int* const next = &ticket;
    return (*next)++;
}

/* Functions as values. */

static int Longer(const Boat* boat, int value) {
    return boat->length > value;
}

static int Sum(const Boat* boat, int value) {
    return boat->length + value;
}

static int (*const kRules[])(const Boat*, int) = {Longer, &Sum, Lighthouse_Judge};

int Harbour_Judge(Boat* boat, int value) {
    int (*old)() = (int (*)())boat->rule;
    if (!old) boat->rule = Longer;
    return boat->rule(boat, value) * 100 + (*boat->rule)(boat, value + 1) * 10 + (old ? old(boat, value) : 5);
}

int Harbour_JudgeAll(const Boat* boat, int value) {
    int i, result = 0;
    for (i = 0; i < 3; i++) result = result * 100 + kRules[i](boat, value);
    return result;
}

BoatRule Harbour_Rule(int kind) {
    return kind == 3 ? Lighthouse_Judge : kRules[kind];
}

/* Variables that something takes the address of. */

int Harbour_Overrun(int index) {
    int before[2] = {0}, *p = before;
    int behind[2] = {0}, *q = behind;
    p[index] = 1;
    return p[0] + p[1] + q[0] + q[1];
}

static void Divide(int value, int* tens, int* ones) {
    *tens = value / 10;
    *ones = value % 10;
}

int Harbour_Split(int value) {
    int parts[2], tens;
    struct {
        int tens, *ones;
    } both;
    Divide(value, &tens, &parts[1]);
    both.ones = &parts[0];
    Divide(tens * 10 + 7, &both.tens, both.ones);
    {
        int tens = 4;
        int* four = &tens;
        value = value * 10 + *four;
    }
    return value * 1000 + both.tens * 100 + parts[0] * 10 + parts[1];
}

/* Each call has its own height. */
int Harbour_Tower(int height, int* below) {
    if (below) height += *below * 10;
    return height % 10 == 3 ? height : Harbour_Tower(height % 10 + 1, &height);
}

/* Structures as values. */

Point Harbour_Middle(Point a, Point b) {
    Point middle = {(a.x + b.x) / 2, (a.y + b.y) / 2};
    return middle;
}

float Harbour_Move(Point* point, const Point* by) {
    const Point before = *point;
    *point = (Point){before.x + by->x, before.y + by->y};
    return Harbour_Middle(before, *point).x;
}

/* Sizes. */

typedef char PointerSized[sizeof(char*) * 2];
static char sText[] = "seven!";
static short sTable[2][3] = {{1, 2, 3}, {4, 5}};

int Harbour_Sizes(int which) {
    switch (which) {
    case 0:
        return sizeof(Boat);
    case 1:
        return offsetof(Boat, cargo);
    case 2:
        return sizeof(PointerSized);
    case 3:
        return sizeof sText + sizeof(Boat*);
    case 4:
        return (int)((char*)&((Boat*)0)->logs[1] - (char*)0);
    default:
        return sTable[1][1] * 10 + sTable[1][2] + (int)(sTable[1] - sTable[0]);
    }
}

/* Any number of arguments. */

static int SumList(const char* kinds, va_list list) {
    int sum = 0;
    for (; *kinds; kinds++) {
        if (*kinds == 'p') {
            sum += *va_arg(list, int*);
        } else {
            sum += *kinds == 'd' ? (int)va_arg(list, double) : va_arg(list, int);
        }
    }
    return sum;
}

int Harbour_Sum(const char* kinds, ...) {
    va_list list;
    int sum;
    va_start(list, kinds);
    sum = SumList(kinds, list);
    va_end(list);
    return sum;
}

int Harbour_SumThree(int* a, float b, int c) {
    return Harbour_Sum("pdi", a, b, c);
}

/* Functions of the host. */

static int Double(int value) {
    return value * 2;
}

int Harbour_AskHost(const char* text) {
    int sum = 1;
    const char* found = FindLetter(text, 'x');
    Repeat(Double, 4, &sum);
    return Note("%s", text) * 1000 + (found ? (int)(found - text) : 9) * 100 + sum + (int)Halve(5.0);
}

/* Pointers and numbers. */

int Harbour_ReadRaw(void* memory) {
    unsigned int address = (unsigned int)memory;
    *(short*)((char*)memory + 12) = 25;
    *(int*)(address + 16) = 0x01020304;
    return ((Boat*)address)->length * 10 + ((unsigned char*)memory)[17];
}

/* The preprocessor, and what GNU C adds. */

#define SET_LENGTH(boat, value)                                                                                        \
    do {                                                                                                               \
        (boat)->length = (value);                                                                                      \
        (boat)->state.deck = 5;                                                                                        \
    } while (0)
#define FIELD(boat, name) (*(__typeof__((boat)->name)*)((char*)(boat) + offsetof(Boat, name)))
#define LARGER(a, b)                                                                                                   \
    ({                                                                                                                 \
        __typeof__(a) a_ = (a);                                                                                        \
        a_ > (b) ? a_ : (b);                                                                                           \
    })

int Harbour_Macros(Boat* boat, volatile int* number) {
    SET_LENGTH(boat, LARGER(*number, 12));
    FIELD(boat, cargo) = 1LL << 40;
    FIELD(boat, name) = sText;
    __builtin_memcpy(sText, "S", 1);
    *number = (int)(boat->cargo >> 36);
    return boat->length * 10 + boat->state.deck + boat->state.isAway + (boat->name[0] == 'S') + D_01F00010;
}

/* Floats, which the PS2 rounds toward zero. */

int Harbour_Fill(float step) {
    float level = 0.0f;
    int frames = 0;
    for (; level < 1.0f; frames++) level += step;
    return frames;
}

float Harbour_Add(float a, float b) {
    return a + b;
}

float Harbour_AddOnOneLine(float a, float b) {return a + b;}

float Harbour_AddOutside(float a, float b) {
    return AddOutside(a, b) + b;
}

float Harbour_AddInside(float a, float b) {
    return AddLikeCaller(a, b);
}

float Harbour_CallBack(float a, float b) {
    return CallBack(Harbour_Add, a, b);
}

float Harbour_Root(float value) {
    return __builtin_sqrtf(value);
}

/* The compiler rounds what it works out itself to the nearest number, and so do the PS2's functions for doubles. */

enum { PIERS = 3 };
static const float kPart = 1.0f / PIERS;

float Harbour_Constant(int which) {
    static const float kParts[] = {1 / (float)PIERS, 0.1};
    const float part = 0.1;
    return which == 0 ? -(1.0f / 3.0f) : which == 1 ? part : which < 4 ? kParts[which - 2] : which == 4 ? 1.0f / PIERS : kPart;
}

float Harbour_Scale(float value) {
    value *= 0.1;
    return value;
}

double Harbour_ScaleDouble(double value, int which) {
    switch (which) {
    case 0:
        return value * 0.1;
    case 1:
        return value / 3 - 1;
    default:
        return value += 0x3p-54;
    }
}

int Harbour_ScaleInt(int value) {
    value *= 2.5;
    return value;
}

/* The last two don't fit in registers everywhere. */
int Harbour_Tenth(int a, int b, int c, int d, int e, int f, int g, int h, const int* i, const int* j) {
    return a + b + c + d + e + f + g + h + *i * 100 + *j * 1000;
}

/* lighthouse.c passes more than fits. */
int Harbour_Berth(short pier, unsigned char number, Depth depth) {
    Depth* deepest = &depth;
    return pier * 1000 + number + *deepest;
}

int Harbour_Wind(const char* place) {
    return place[0] - 'a';
}
