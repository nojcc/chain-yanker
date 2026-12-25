/* The parts of the PS2's C library that the game's loading code calls. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game/decomp.h"

/* The class of each character, starting after the entry for EOF. The loading
 * code only asks about bit 0, upper case, so the other bits aren't set. */
unsigned char D_0045F039[256] = {
    ['A'] = 1, ['B'] = 1, ['C'] = 1, ['D'] = 1, ['E'] = 1, ['F'] = 1, ['G'] = 1, ['H'] = 1, ['I'] = 1,
    ['J'] = 1, ['K'] = 1, ['L'] = 1, ['M'] = 1, ['N'] = 1, ['O'] = 1, ['P'] = 1, ['Q'] = 1, ['R'] = 1,
    ['S'] = 1, ['T'] = 1, ['U'] = 1, ['V'] = 1, ['W'] = 1, ['X'] = 1, ['Y'] = 1, ['Z'] = 1,
};

void* func_003A52F0(void* data, int value, unsigned int size) {
    return memset(data, value, size);
}

/* strcpy */
char* func_003A57C4(char* to, const char* from) {
    return strcpy(to, from);
}

/* strncpy */
void func_003A5DA0(char* to, const char* from, int size) {
    strncpy(to, from, (size_t)size);
}

/* sprintf. Its only caller has a buffer of this size. */
int func_003A6C58(char* to, const char* format, ...) {
    enum { SIZE = 0x80 };
    va_list arguments;
    int length;
    va_start(arguments, format);
    length = vsnprintf(to, SIZE, format, arguments);
    va_end(arguments);
    return length;
}

/* strcmp */
int func_003A5678(const char* a, const char* b) {
    return strcmp(a, b);
}

/* strncmp */
int func_003A5BD8(const void* a, const void* b, size_t size) {
    return strncmp(a, b, size);
}

/* strchr */
char* func_003A54D8(const char* text, int character) {
    return strchr(text, character);
}

/* strtok */
char* func_003A9470(char* text, const char* delimiters) {
    static char* rest;
    char* start = text != NULL ? text : rest;
    if (start == NULL) {
        return NULL;
    }
    start += strspn(start, delimiters);
    if (*start == '\0') {
        rest = NULL;
        return NULL;
    }
    rest = start + strcspn(start, delimiters);
    if (*rest == '\0') {
        rest = NULL;
    } else {
        *rest++ = '\0';
    }
    return start;
}
