#pragma once
#include "crt.h"
CRT_C void* memcpy(void* to, const void* from, size_t size);  // these three: the original links thunks
CRT_C void* memset(void* to, int value, size_t size);
CRT_C int memcmp(const void* a, const void* b, size_t size);
CRT void* memmove(void* to, const void* from, size_t size);
CRT void* memchr(const void* s, int c, size_t size);
CRT_INTRINSIC size_t strlen(const char* s) {
    const char* p = s;
    while (*p)
        p++;
    return p - s;
}
CRT_INTRINSIC char* strcpy(char* to, const char* from) {
    char* p = to;
    while ((*p++ = *from++)) {
    }
    return to;
}
CRT_INTRINSIC char* strcat(char* to, const char* from) {
    strcpy(to + strlen(to), from);
    return to;
}
CRT int strcmp(const char* a, const char* b);
CRT int strncmp(const char* a, const char* b, size_t n);
CRT char* strncpy(char* to, const char* from, size_t n);
CRT char* strncat(char* to, const char* from, size_t n);
CRT int strcoll(const char* a, const char* b);
CRT size_t strcspn(const char* s, const char* set);
CRT char* strpbrk(const char* s, const char* set);
CRT char* strchr(const char* s, int c);
CRT char* strrchr(const char* s, int c);
CRT char* strstr(const char* s, const char* what);
CRT char* strerror(int error);
