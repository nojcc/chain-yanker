/* The functions of C's library that translated code can use. It can't include the system's
 * headers, because its pointers and its size_t have 4 bytes. */
#ifndef PS2_LIBC_H
#define PS2_LIBC_H

#include <stdarg.h>
#include <stddef.h>

#ifdef __cplusplus
#include <cctype>
#include <cmath>
#include <cstring>

extern "C" {
#else
void* memcpy(void* to, const void* from, size_t size);
void* memset(void* to, int value, size_t size);
int strcmp(const char* a, const char* b);
int strncmp(const char* a, const char* b, size_t size);
char* strcpy(char* to, const char* from);
char* strncpy(char* to, const char* from, size_t size);
void* memmove(void* to, const void* from, size_t size);
size_t strspn(const char* text, const char* characters);
size_t strcspn(const char* text, const char* characters);
int tolower(int character);
float atan2f(float y, float x);
float cosf(float angle);
float fabsf(float number);
float sinf(float angle);
float sqrtf(float number);
float tanf(float angle);
#endif

/* vsnprintf for arguments of translated code: %s takes an address of 4 bytes, and %ld a number of
 * 8, as on the PS2. It writes no more than the text and the 0 after it. */
int Ps2_Format(char* to, size_t size, const char* format, va_list arguments);

#ifdef __cplusplus
}
#endif

#endif
