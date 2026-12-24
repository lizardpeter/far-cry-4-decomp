#pragma once
#include "crt.h"
typedef struct __declspec(align(16)) { unsigned long long part[2]; } _JBTYPE;
typedef _JBTYPE jmp_buf[16];
CRT __attribute__((returns_twice)) int _setjmp(jmp_buf state, void* frame);
CRT __attribute__((noreturn)) void longjmp(jmp_buf state, int value);
#define setjmp(state) _setjmp(state, __builtin_frame_address(0))
