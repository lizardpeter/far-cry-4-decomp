// The C runtime's setjmp and longjmp, which put back every register that a function has to preserve. (clang's __builtin_longjmp doesn't: a caller
// found another value in one.) Without a frame, longjmp only does that and runs no handlers on the way: for code in C, with nothing to destroy.
#pragma once
typedef struct __declspec(align(16)) {
    unsigned long long part[2];
} JumpState[16];
extern "C" __declspec(dllimport) __attribute__((returns_twice)) int SetJump(void* state, void* frame) __asm__("_setjmp");
extern "C" __declspec(dllimport) __attribute__((noreturn)) void LongJump(void* state, int value) __asm__("longjmp");
#define FC4_SETJUMP(state) SetJump(state, nullptr)
#define FC4_LONGJUMP(state) LongJump(state, 1)
