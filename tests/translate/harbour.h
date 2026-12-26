/* A small made-up program for ../translate_test.cpp. harbour.c and lighthouse.c have it. */
#ifndef HARBOUR_H
#define HARBOUR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "boat.h"

/* symbols.txt says where these are, or their names do. */
extern Boat gBoats[4];
extern Boat *gFirst, *gLast;
extern int D_01F00010;
extern int D_01F00010; /* like another header that has it too */

/* The program finds room for these. */
extern int Harbour_Visits;
extern const char* Harbour_Names[3];

Boat* Harbour_Arrive(Boat* boat);
int Harbour_Count(void);
int Harbour_SumLengths(const Boat* boats, int count);
int Harbour_Walk(int* numbers);
int Harbour_IsBetween(const Boat* boat, const Boat* first, const Boat* last);
const char* Harbour_Kind(int kind);
int Harbour_Spell(void);
int Harbour_Judge(Boat* boat, int value);
int Harbour_JudgeAll(const Boat* boat, int value);
BoatRule Harbour_Rule(int kind);
int Harbour_Overrun(int index);
int Harbour_Split(int value);
int Harbour_Tower(int height, int* below);
Point Harbour_Middle(Point a, Point b);
float Harbour_Move(Point* point, const Point* by);
int Harbour_Ticket(void);
int Harbour_Sizes(int which);
int Harbour_Sum(const char* kinds, ...);
int Harbour_SumThree(int* a, float b, int c);
int Harbour_AskHost(const char* text);
int Harbour_ReadRaw(void* memory);
int Harbour_Macros(Boat* boat, volatile int* number);
int Harbour_Fill(float step);
float Harbour_Add(float a, float b);
float Harbour_AddOnOneLine(float a, float b);
float Harbour_AddOutside(float a, float b);
float Harbour_AddInside(float a, float b);
float Harbour_CallBack(float a, float b);
float Harbour_Root(float value);
float Harbour_Constant(int which);
float Harbour_Scale(float value);
double Harbour_ScaleDouble(double value, int which);
int Harbour_ScaleInt(int value);
int Harbour_Tenth(int a, int b, int c, int d, int e, int f, int g, int h, const int* i, const int* j);

int Lighthouse_Judge(const Boat* boat, int value);
int Lighthouse_KnowsRule(BoatRule rule);
const char* Lighthouse_FirstName(void);
int Lighthouse_FindBerth(int pier, int number, int depth);
int Lighthouse_Wind(void);

#ifdef __cplusplus
}
#endif

#endif
