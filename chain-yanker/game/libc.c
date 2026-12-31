/* The parts of the PS2's C library that the game's code calls. */
#include "ps2/libc.h"

void* func_003A52F0(void* data, int value, unsigned int size) {
    return memset(data, value, size);
}

/* memcpy */
void* func_003A5148(void* to, const void* from, unsigned int size) {
    return memcpy(to, from, size);
}

/* memmove */
void* func_003A51F4(void* to, const void* from, unsigned int size) {
    return memmove(to, from, size);
}

/* strcpy */
char* func_003A57C4(char* to, const char* from) {
    return strcpy(to, from);
}

/* strncpy */
void func_003A5DA0(char* to, const char* from, int size) {
    strncpy(to, from, (size_t)size);
}

/* sprintf, for buffers of at least this size. */
int func_003A6C58(char* to, const char* format, ...) {
    enum { SIZE = 0x80 };
    va_list arguments;
    int length;
    va_start(arguments, format);
    length = Ps2_Format(to, SIZE, format, arguments);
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
    while (*text != (char)character) {
        if (*text++ == '\0') {
            return NULL;
        }
    }
    return (char*)text;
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

/* sinf */
float func_003A19F8(float angle) {
    return sinf(angle);
}
