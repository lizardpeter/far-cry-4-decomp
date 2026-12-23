// The few Windows declarations the reconstruction needs, with the SDK's names: they are part of decorated names.
#pragma once
#include "fc4.h"

struct HWND__;
struct HINSTANCE__;
struct HICON__;
typedef HWND__* HWND;
typedef HICON__* HCURSOR;

union _LARGE_INTEGER {
    long long QuadPart;
};
struct tagPOINT {
    long x, y;
};
struct tagMSG {
    HWND hwnd;
    unsigned int message;
    uint64 wParam;
    long long lParam;
    uint32 time;
    tagPOINT pt;
};
FC4_SIZE(tagMSG, 0x30);

#define FC4_WINAPI extern "C" __declspec(dllimport)

FC4_WINAPI int QueryPerformanceCounter(_LARGE_INTEGER* count);
FC4_WINAPI int QueryPerformanceFrequency(_LARGE_INTEGER* frequency);
FC4_WINAPI uint32 GetTickCount();
