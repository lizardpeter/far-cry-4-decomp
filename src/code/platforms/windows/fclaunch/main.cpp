// The window procedure and message pump. Only the Xbox 360's fclaunch/main.cpp is known by path; the PC file isn't.
#include "code/core/basic/singleton.h"
#include "code/core/containers/vector.h"
#include "code/engine/engine.h"
#include "code/engineservices/engineservices.h"
#include "code/engineservices/timer/timer.h"
#include "code/graphicsrenderer/renderer/scenerendererfacade.h"
#include "windows_decls.h"

struct tagSTICKYKEYS {
    unsigned int cbSize;
    uint32 dwFlags;
};
struct tagTOGGLEKEYS {
    unsigned int cbSize;
    uint32 dwFlags;
};
struct tagFILTERKEYS {
    unsigned int cbSize;
    uint32 dwFlags;
    uint32 iWaitMSec;
    uint32 iDelayMSec;
    uint32 iRepeatMSec;
    uint32 iBounceMSec;
};
FC4_SIZE(tagFILTERKEYS, 0x18);

enum {
    SPI_GETFILTERKEYS = 0x32,
    SPI_SETFILTERKEYS = 0x33,
    SPI_GETTOGGLEKEYS = 0x34,
    SPI_SETTOGGLEKEYS = 0x35,
    SPI_GETSTICKYKEYS = 0x3A,
    SPI_SETSTICKYKEYS = 0x3B,
};
enum : uint32 { KEYS_ON = 1, KEYS_HOTKEYACTIVE = 4, KEYS_CONFIRMHOTKEY = 8 };  // SKF_, TKF_ and FKF_ have one value
enum { WA_INACTIVE, WA_ACTIVE, WA_CLICKACTIVE };
enum { VK_RETURN = 13 };
enum { SC_KEYMENU = 0xF100, SC_SCREENSAVE = 0xF140, SC_MONITORPOWER = 0xF170 };
enum {
    WM_CREATE = 0x001,
    WM_DESTROY = 0x002,
    WM_SIZE = 0x005,
    WM_ACTIVATE = 0x006,
    WM_SETFOCUS = 0x007,
    WM_KILLFOCUS = 0x008,
    WM_QUERYENDSESSION = 0x011,
    WM_QUIT = 0x012,
    WM_ENDSESSION = 0x016,
    WM_SETCURSOR = 0x020,
    WM_STYLECHANGED = 0x07D,
    WM_KEYDOWN = 0x100,
    WM_CHAR = 0x102,
    WM_SYSCHAR = 0x106,
    WM_SYSCOMMAND = 0x112,
    WM_LBUTTONDOWN = 0x201,
    WM_RBUTTONDOWN = 0x204,
    WM_MBUTTONDOWN = 0x207,
    WM_ENTERMENULOOP = 0x211,
    WM_EXITMENULOOP = 0x212,
    WM_CAPTURECHANGED = 0x215,
    WM_DEVICECHANGE = 0x219,
    WM_ENTERSIZEMOVE = 0x231,
    WM_EXITSIZEMOVE = 0x232,
};
enum { PM_REMOVE = 1 };

FC4_WINAPI int SystemParametersInfoA(unsigned int action, unsigned int param, void* data, unsigned int winIni);
FC4_WINAPI void PostQuitMessage(int exitCode);
FC4_WINAPI HCURSOR SetCursor(HCURSOR cursor);
FC4_WINAPI long long DefWindowProcA(HWND hwnd, unsigned int message, uint64 wParam, long long lParam);
FC4_WINAPI int PeekMessageA(tagMSG* message, HWND hwnd, unsigned int first, unsigned int last, unsigned int remove);
FC4_WINAPI int TranslateMessage(const tagMSG* message);
FC4_WINAPI long long DispatchMessageA(const tagMSG* message);
FC4_WINAPI int PostMessageA(HWND hwnd, unsigned int message, uint64 wParam, long long lParam);

void PC_AcquireDevices(bool acquire, HWND hwnd);
void PC_AcquireMouse();
void PC_UpdateHIDDevicesFocus(bool hasFocus, HWND hwnd);
void PC_AddKeyboardCharacter(unsigned short character);
void PC_DeviceChange(uint64 wParam, long long lParam);
void ResetInput(bool hasFocus, HWND hwnd, bool fullscreen);

namespace Device3D {
FC4_EXTERN const uint32 wmToggledFullscreen;
}

class CInput {
    FC4_SINGLETON(CInput)
    void Update();
    void AcquireMouse();
    void ClipMouseToScreen(HWND hwnd, bool clip);
    void ClearBuffer();     // empty in this build
    void UnacquireMouse();  // empty in this build
};
class CNomadNotificationManager {
    FC4_SINGLETON(CNomadNotificationManager)
    void SendNotification(uint32 notification);
};
enum { eNotification_InputEnabled = 0x1B, eNotification_InputDisabled = 0x1C };  // our names
class CInputController {
public:
    unsigned char unk_000[0x129];
    bool m_resetRequested;  // our names for the two
    unsigned char unk_12A[0x1E];
    bool m_isEnabled;
};
FC4_OFFSET(CInputController, m_isEnabled, 0x148);
class CTerminal {
public:
    virtual unsigned char GetTerminalIndex() const;
    virtual CInputController& GetInputController();
};
class CTerminalManager {
    FC4_SINGLETON(CTerminalManager)
    __forceinline CTerminal* GetFirstTerminal() { return m_terminals.Size() == 0 ? nullptr : m_terminals[0]; }  // our name

    void* unk_00;
    ndVector<CTerminal*> m_terminals;
};
class ISoundSystem {
public:
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    virtual void unk_20();
    virtual void unk_21();
    virtual void unk_22();
    virtual void unk_23();
    virtual void unk_24();
    virtual bool DebugOutOfFocus();
    virtual void Mute(bool mute, float fadeTime);
};
ISoundSystem* GetSoundSystem();

FC4_EXTERN_STATIC(bool, g_noMouseMode);
FC4_EXTERN_STATIC(bool, g_noMouseExMode);
FC4_EXTERN_STATIC(bool, g_hasFocus);
FC4_EXTERN_STATIC(HCURSOR, g_defaultCursor);
FC4_STATIC(tagSTICKYKEYS, g_startupStickyKeys) = {sizeof(tagSTICKYKEYS), 0};
FC4_STATIC(tagTOGGLEKEYS, g_startupToggleKeys) = {sizeof(tagTOGGLEKEYS), 0};
FC4_STATIC(tagFILTERKEYS, g_startupFilterKeys) = {sizeof(tagFILTERKEYS), 0, 0, 0, 0, 0};

// 1819A3D20. With `enable`, the settings from before the game; otherwise the shortcuts are off, unless in use.
void EnableAccessibilityShortcutKeys(bool enable) {
    if (enable) {
        SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(tagSTICKYKEYS), &g_startupStickyKeys, 0);
        SystemParametersInfoA(SPI_SETTOGGLEKEYS, sizeof(tagTOGGLEKEYS), &g_startupToggleKeys, 0);
        SystemParametersInfoA(SPI_SETFILTERKEYS, sizeof(tagFILTERKEYS), &g_startupFilterKeys, 0);
        return;
    }
    tagSTICKYKEYS stickyKeys = g_startupStickyKeys;
    if (!(stickyKeys.dwFlags & KEYS_ON)) {
        stickyKeys.dwFlags &= ~(KEYS_HOTKEYACTIVE | KEYS_CONFIRMHOTKEY);
        SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(stickyKeys), &stickyKeys, 0);
    }
    tagTOGGLEKEYS toggleKeys = g_startupToggleKeys;
    if (!(toggleKeys.dwFlags & KEYS_ON)) {
        toggleKeys.dwFlags &= ~(KEYS_HOTKEYACTIVE | KEYS_CONFIRMHOTKEY);
        SystemParametersInfoA(SPI_SETTOGGLEKEYS, sizeof(toggleKeys), &toggleKeys, 0);
    }
    tagFILTERKEYS filterKeys = g_startupFilterKeys;
    if (!(filterKeys.dwFlags & KEYS_ON)) {
        filterKeys.dwFlags &= ~(KEYS_HOTKEYACTIVE | KEYS_CONFIRMHOTKEY);
        SystemParametersInfoA(SPI_SETFILTERKEYS, sizeof(filterKeys), &filterKeys, 0);
    }
}

static __forceinline void ClipMouse(HWND hwnd, bool clip) {  // our name
    if (!g_noMouseMode && !g_noMouseExMode)
        CInput::GetInstance()->ClipMouseToScreen(hwnd, clip);
}

static __forceinline void EnableTerminalInput() {  // our name
    if (CTerminal* terminal = CTerminalManager::GetInstance()->GetFirstTerminal()) {
        CInputController& controller = terminal->GetInputController();
        if (controller.m_isEnabled != true)
            CNomadNotificationManager::GetInstance()->SendNotification(eNotification_InputEnabled);
        controller.m_isEnabled = true;
    }
}

// The original's is a static local of WndProc; this gives ours its symbol.
extern bool mutingState __asm__("?mutingState@?BH@??WndProc@@YA_JPEAUHWND__@@I_K_J@Z@4_NA");
bool mutingState = false;

// 1819A79B0
long long WndProc(HWND hwnd, unsigned int message, uint64 wParam, long long lParam) {
    switch (message) {
    case WM_CREATE:
        SystemParametersInfoA(SPI_GETSTICKYKEYS, sizeof(tagSTICKYKEYS), &g_startupStickyKeys, 0);
        SystemParametersInfoA(SPI_GETTOGGLEKEYS, sizeof(tagTOGGLEKEYS), &g_startupToggleKeys, 0);
        SystemParametersInfoA(SPI_GETFILTERKEYS, sizeof(tagFILTERKEYS), &g_startupFilterKeys, 0);
        EnableAccessibilityShortcutKeys(false);
        PC_AcquireDevices(true, hwnd);
        if (!g_noMouseMode) {
            PC_AcquireMouse();
            PC_UpdateHIDDevicesFocus(true, hwnd);
            CInput::GetInstance()->Update();
            ClipMouse(hwnd, true);
        }
        break;

    case WM_DESTROY:
        SceneRendererFacade::SetLoopEnabled(false);
        EnableAccessibilityShortcutKeys(true);
        PostQuitMessage(0);
        break;

    case WM_SIZE:
        ClipMouse(hwnd, true);
        SceneRendererFacade::OnResize();
        break;

    case WM_ACTIVATE: {
        ISoundSystem* soundSystem = GetSoundSystem();
        const unsigned int active = wParam & 0xFFFF;
        const bool minimized = (wParam & 0xFFFF0000) != 0;
        if (active == WA_INACTIVE) {
            EnableAccessibilityShortcutKeys(true);
            if (soundSystem && soundSystem->DebugOutOfFocus() && !mutingState) {
                soundSystem->Mute(true, 0.0f);
                mutingState = true;
            }
        } else if ((active == WA_ACTIVE || active == WA_CLICKACTIVE) && !minimized) {
            EnableAccessibilityShortcutKeys(false);
            if (soundSystem && soundSystem->DebugOutOfFocus() && mutingState) {
                soundSystem->Mute(false, 0.0f);
                mutingState = false;
            }
        }
        break;
    }

    case WM_SETFOCUS:
        g_hasFocus = true;
        CTimer::GetInstance()->ResetCatchupAccumulation();
        ResetInput(true, hwnd, SceneRendererFacade::GetIsFullscreen());
        if (CInput::GetInstance())
            CInput::GetInstance()->ClearBuffer();
        PC_UpdateHIDDevicesFocus(true, hwnd);
        if (CTerminalManager::GetInstance())
            EnableTerminalInput();
        ClipMouse(hwnd, true);
        break;

    case WM_KILLFOCUS:
        g_hasFocus = false;
        ResetInput(false, hwnd, SceneRendererFacade::GetIsFullscreen());
        if (CInput::GetInstance())
            CInput::GetInstance()->ClearBuffer();
        if (CEngine::GetInstance()->BloombergEnable() && CEngineServices::GetInstance()->GetShouldLockWorkStation()) {
            CEngineServices::GetInstance()->LockWorkStation();
            break;
        }
        PC_UpdateHIDDevicesFocus(false, hwnd);
        if (CTerminalManager::GetInstance()) {
            if (CTerminal* terminal = CTerminalManager::GetInstance()->GetFirstTerminal()) {
                terminal->GetInputController().m_resetRequested = true;
                CInputController& controller = terminal->GetInputController();
                if (controller.m_isEnabled)
                    CNomadNotificationManager::GetInstance()->SendNotification(eNotification_InputDisabled);
                controller.m_isEnabled = false;
            }
        }
        ClipMouse(hwnd, false);
        break;

    case WM_QUERYENDSESSION:
        return 1;

    case WM_ENDSESSION:
        return 0;

    case WM_SETCURSOR:
        if (!g_noMouseMode && !g_noMouseExMode) {
            SetCursor(g_hasFocus ? nullptr : g_defaultCursor);
            return 1;
        }
        break;

    case WM_STYLECHANGED:
        ClipMouse(hwnd, true);
        break;

    case WM_KEYDOWN:
        if (CEngine::GetInstance()->BloombergEnable() && CEngineServices::GetInstance()->GetShouldLockWorkStation())
            CEngineServices::GetInstance()->LockWorkStation();
        break;

    case WM_CHAR: {
        const unsigned short repeat = (unsigned short)lParam;
        for (unsigned int i = 0, count = repeat < 8 ? repeat : 8; i < count; ++i)
            PC_AddKeyboardCharacter((unsigned short)wParam);
        break;
    }

    case WM_SYSCHAR:
        if (wParam == VK_RETURN)
            SceneRendererFacade::ToggleFullscreen();
        break;

    case WM_SYSCOMMAND:
        if (wParam == SC_KEYMENU || wParam == SC_SCREENSAVE || wParam == SC_MONITORPOWER)
            return 0;
        break;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        CInput::GetInstance()->ClearBuffer();
        CInput::GetInstance()->AcquireMouse();
        PC_UpdateHIDDevicesFocus(true, hwnd);
        if (CTerminalManager::GetInstance())
            EnableTerminalInput();
        ClipMouse(hwnd, true);
        break;

    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
        CInput::GetInstance()->UnacquireMouse();
        ClipMouse(hwnd, false);
        break;

    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        CInput::GetInstance()->AcquireMouse();
        PC_UpdateHIDDevicesFocus(true, hwnd);
        EnableTerminalInput();
        ClipMouse(hwnd, true);
        break;

    case WM_CAPTURECHANGED:
        break;

    case WM_DEVICECHANGE:
        PC_DeviceChange(wParam, lParam);
        break;

    default:
        if (message == Device3D::wmToggledFullscreen)
            ResetInput(g_hasFocus, nullptr, wParam != 0);
        break;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

// 18083C500. True when the game should end. With `repostQuit`, what is left in the queue is thrown away and WM_QUIT put
// back for the next pump instead.
bool PumpSystemMessagesNative(bool repostQuit) {
    tagMSG message;
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            if (!repostQuit)
                return true;
            tagMSG discarded;
            while (PeekMessageA(&discarded, nullptr, 0, 0, PM_REMOVE)) {
            }
            PostMessageA(nullptr, WM_QUIT, 0, 0);
            return false;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return false;
}
