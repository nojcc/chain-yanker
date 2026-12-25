/* What the made-up program calls that isn't translated. ../translate_test.cpp has these functions. */
#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#ifdef __cplusplus
extern "C" {
#endif

struct Boat;

int CountLetters(const char* text);
const char* FindLetter(const char* text, int letter);
void Repeat(int (*step)(int), int times, int* sum);
int Note(const char* format, ...);
double Halve(double value);

#ifdef __cplusplus
}
#endif

#endif
