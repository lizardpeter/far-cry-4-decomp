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

// For the window modes (code/platforms/windows/graphicstoolbox/device3d).
struct HMONITOR__;
using HMONITOR = HMONITOR__*;
struct MONITORINFO {
    uint32 cbSize;
    RECT rcMonitor;
    RECT rcWork;
    uint32 dwFlags;
};
struct DISPLAY_DEVICEA {
    uint32 cb;
    char DeviceName[32];
    char DeviceString[128];
    uint32 StateFlags;
    char DeviceID[128];
    char DeviceKey[128];
};
struct DEVMODEA {
    unsigned char dmDeviceName[32];
    unsigned short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    unsigned char unk_28[0x6c - 0x28];
    uint32 dmPelsWidth, dmPelsHeight;
    uint32 dmDisplayFlags, dmDisplayFrequency;
    unsigned char unk_7c[0x9c - 0x7c];
};
FC4_OFFSET(DEVMODEA, dmPelsWidth, 0x6c);
FC4_OFFSET(DEVMODEA, dmDisplayFrequency, 0x78);
FC4_SIZE(DEVMODEA, 0x9c);

FC4_CRT int ShowWindow(HWND window, int command);
FC4_CRT int SetWindowPos(HWND window, HWND insertAfter, int x, int y, int width, int height, unsigned int flags);
FC4_CRT long SetWindowLongA(HWND window, int index, long value);
FC4_CRT int AdjustWindowRectEx(RECT* rect, uint32 style, int menu, uint32 exStyle);
FC4_CRT int PostMessageA(HWND window, unsigned int message, uint64 wParam, long long lParam);
FC4_CRT HMONITOR MonitorFromWindow(HWND window, uint32 flags);
FC4_CRT int GetMonitorInfoA(HMONITOR monitor, MONITORINFO* info);
FC4_CRT int EnumDisplayDevicesA(const char* device, uint32 index, DISPLAY_DEVICEA* display, uint32 flags);
FC4_CRT int EnumDisplaySettingsA(const char* device, uint32 mode, DEVMODEA* settings);

constexpr int GWL_EXSTYLE = -20;
enum : uint32 { WS_POPUP = 0x80000000, WS_VISIBLE = 0x10000000, WS_OVERLAPPEDWINDOW = 0x00CF0000, WS_SIZEBOX = 0x00040000,
                WS_MAXIMIZEBOX = 0x00010000 };
enum : uint32 { WS_EX_TOPMOST = 0x8, WS_EX_WINDOWEDGE = 0x100, WS_EX_CLIENTEDGE = 0x200, WS_EX_APPWINDOW = 0x40000 };
enum : unsigned int { SWP_NOZORDER = 0x4, SWP_FRAMECHANGED = 0x20, SWP_NOOWNERZORDER = 0x200 };
enum { SW_SHOW = 5, SW_MINIMIZE = 6, SW_RESTORE = 9 };
enum : uint32 { MONITOR_DEFAULTTONEAREST = 2, DISPLAY_DEVICE_ATTACHED_TO_DESKTOP = 1, ENUM_CURRENT_SETTINGS = ~0u };
