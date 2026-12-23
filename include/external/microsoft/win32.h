// The Win32 types and functions used by src/ (partial). Our file: declared by hand, so that no Windows SDK is needed.
#pragma once
#include "fc4.h"

using WCHAR = unsigned short;  // the original treats wchar_t as unsigned short: its signatures decorate as G
#define FC4_WIDE(text) reinterpret_cast<const WCHAR*>(u##text)

using HRESULT = long;
using HANDLE = void*;
struct HWND__;
using HWND = HWND__*;
struct tagPOINT {
    long x, y;
};
using POINT = tagPOINT;
struct tagRECT {
    long left, top, right, bottom;
};
using RECT = tagRECT;
struct _GUID {
    uint32 Data1;
    unsigned short Data2, Data3;
    unsigned char Data4[8];
};

FC4_CRT int GetClientRect(HWND window, RECT* rect);
FC4_CRT int ClientToScreen(HWND window, POINT* point);
FC4_CRT int ScreenToClient(HWND window, POINT* point);
FC4_CRT int ClipCursor(const RECT* rect);
FC4_CRT int GetCursorPos(POINT* point);
FC4_CRT int SetCursorPos(int x, int y);
FC4_CRT int IsWindow(HWND window);
FC4_CRT long GetWindowLongA(HWND window, int index);
FC4_CRT HWND GetParent(HWND window);
FC4_CRT int SetEvent(HANDLE event);

constexpr int GWL_STYLE = -16;
constexpr uint32 WS_CHILD = 0x40000000;
