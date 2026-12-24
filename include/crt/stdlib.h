#pragma once
#include "crt.h"
CRT void* malloc(size_t size);
CRT void* calloc(size_t count, size_t size);
CRT void* realloc(void* p, size_t size);
CRT void free(void* p);
CRT void abort(void);
CRT void exit(int code);
CRT int atoi(const char* s);
CRT double atof(const char* s);
CRT double strtod(const char* s, char** end);
CRT long strtol(const char* s, char** end, int radix);
CRT unsigned long strtoul(const char* s, char** end, int radix);
CRT char* getenv(const char* name);
CRT int system(const char* command);
CRT int rand(void);
CRT void srand(unsigned seed);
CRT_INTRINSIC int abs(int x) { return x < 0 ? -x : x; }
#define RAND_MAX 0x7fff
#define EXIT_FAILURE 1
#define EXIT_SUCCESS 0
