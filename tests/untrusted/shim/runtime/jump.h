#pragma once
#include <csetjmp>
typedef jmp_buf JumpState;
#define FC4_SETJUMP(state) setjmp(state)
#define FC4_LONGJUMP(state) longjmp(state, 1)
