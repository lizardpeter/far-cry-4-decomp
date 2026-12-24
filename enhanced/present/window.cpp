// Window modes: everything that changes the window or enters and leaves full screen happens here, on the window's own
// thread, when it takes messages. From the render thread each of these calls would wait for the window's thread, which
// may be waiting for the render thread.
#include "fc4_win32.h"
#include "present/com.h"
#include "present/present.h"
#include "runtime/enhanced.h"
#include "runtime/settings.h"

FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* LoadLibraryW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);
FC4_WINAPI HWND GetForegroundWindow();
FC4_WINAPI int GetWindowRect(HWND window, RECT* rect);
FC4_WINAPI long long GetWindowLongPtrA(HWND window, int index);
FC4_WINAPI int IsIconic(HWND window);
FC4_WINAPI uint64 SetTimer(HWND window, uint64 id, unsigned int milliseconds, void* callback);
FC4_WINAPI int KillTimer(HWND window, uint64 id);
FC4_WINAPI long long SetWindowLongPtrA(HWND window, int index, long long value);
using WindowProcedure = long long(HWND, unsigned int, uint64, long long);
FC4_WINAPI long long CallWindowProcA(WindowProcedure* procedure, HWND window, unsigned int message, uint64 wParam, long long lParam);

enum : unsigned int {
    kActivateApp = 0x1C, kDisplayChange = 0x7E, kSysKeyDown = 0x104, kSysChar = 0x106, kTimer = 0x113, kDpiChanged = 0x2E0,
    kApply = 0x8000 + 0x3C4,  // WM_APP and up are the program's; the game uses only 0x793
};
static const uint64 kTimerId = 0xFC40;
static const uint64 kEnter = 0x0D;  // VK_RETURN, and its character

static HWND s_window;
static WindowProcedure* s_gameProcedure;
static void (*s_toggleFullscreen)();
static PresentMode s_mode;
static bool volatile s_exclusive;         // full screen now
static bool volatile s_exclusiveRefused;  // by Windows or the driver: borderless instead

bool PresentWantsExclusive() { return s_mode.exclusive && !s_exclusiveRefused; }
bool PresentIsExclusive() { return s_exclusive; }

void PresentWindowApply() {
    if (s_window)
        PostMessageA(s_window, kApply, 0, 0);
}

bool PresentPickMode(IDXGIOutput* output, unsigned int width, unsigned int height, unsigned int rate, DXGI_MODE_DESC& mode) {
    const auto getModes = [output](unsigned int& count, DXGI_MODE_DESC* modes) {
        return ComCall<Slot::Output_GetDisplayModeList, HRESULT>(output, DXGI_FORMAT_B8G8R8A8_UNORM, 0u, &count, modes);
    };
    unsigned int count = 0;
    if (getModes(count, nullptr) < 0 || !count)
        return false;
    DXGI_MODE_DESC* modes = static_cast<DXGI_MODE_DESC*>(VirtualAlloc(nullptr, count * sizeof(DXGI_MODE_DESC),
                                                                      kMemCommit | kMemReserve, kPageReadWrite));
    if (!modes)
        return false;
    const DXGI_MODE_DESC* best = nullptr;
    bool bestIsInterlaced = false;
    double bestScore = 0.0;
    if (getModes(count, modes) >= 0) {
        for (const DXGI_MODE_DESC* m = modes; m != modes + count; ++m) {
            if (m->Width != width || m->Height != height || !m->RefreshRate.Denominator)
                continue;
            const double hertz = double(m->RefreshRate.Numerator) / m->RefreshRate.Denominator;
            const double score = !rate ? hertz : hertz < rate ? hertz - rate : rate - hertz;
            const bool isInterlaced = m->ScanlineOrdering > 1;
            if (!best || (bestIsInterlaced && !isInterlaced) || (bestIsInterlaced == isInterlaced && score > bestScore)) {
                best = m;
                bestIsInterlaced = isInterlaced;
                bestScore = score;
            }
        }
    }
    if (best)
        mode = *best;
    VirtualFree(modes, 0, 0x8000 /* MEM_RELEASE */);
    return best != nullptr;
}

static MONITORINFO GetMonitor() {
    MONITORINFO monitor = {};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoA(MonitorFromWindow(s_window, MONITOR_DEFAULTTONEAREST), &monitor);
    return monitor;
}

static void SetDisplayMode(IDXGISwapChain* swapChain, IDXGIOutput* output) {
    DXGI_MODE_DESC mode = {};
    const RECT monitor = GetMonitor().rcMonitor;
    // A size the monitor doesn't have is drawn as asked and stretched to the desktop's.
    if (!output || (!PresentPickMode(output, s_mode.width, s_mode.height, g_settings.refresh_rate, mode) &&
                    !PresentPickMode(output, monitor.right - monitor.left, monitor.bottom - monitor.top,
                                     g_settings.refresh_rate, mode))) {
        mode.Width = s_mode.width;
        mode.Height = s_mode.height;
        mode.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    }
    const HRESULT result = swapChain->ResizeTarget(&mode);
    EnhancedLog("exclusive full screen, width", mode.Width);
    EnhancedLog("  height", mode.Height);
    EnhancedLog("  refresh rate, numerator", mode.RefreshRate.Numerator);
    EnhancedLog("  denominator", mode.RefreshRate.Denominator);
    if (result < 0)
        EnhancedLog("  refused:", unsigned(result));
}

static void EnterExclusive(unsigned int& width, unsigned int& height) {
    if (const PresentBackend* backend = PresentGetBackend()) {
        width = s_mode.width;
        height = s_mode.height;
        s_exclusive = backend->enterFullscreen(s_window, width, height);
        s_exclusiveRefused = !s_exclusive;
        return;
    }
    IDXGISwapChain* swapChain = PresentLockChain();
    if (!swapChain)  // the render thread asks again when it has made the right one
        return;
    IDXGIOutput* output = nullptr;
    swapChain->GetContainingOutput(&output);
    const HRESULT result = swapChain->SetFullscreenState(1, output);
    // Without the focus Windows doesn't give full screen. If it left just now, the focus may be back already, with its
    // message taken: then nothing else would ask again. If it stays away, Apply waits for that message.
    if (result == kModeChangeInProgress || (result == kNotCurrentlyAvailable && GetForegroundWindow() != s_window)) {
        SetTimer(s_window, kTimerId, 50, nullptr);
    } else if (result >= 0) {
        s_exclusive = true;
        width = s_mode.width;
        height = s_mode.height;
        SetDisplayMode(swapChain, output);
        PresentMarkStale();  // the flip model presents nothing more until its buffers are resized
    } else {
        EnhancedLog("no exclusive full screen, borderless instead:", unsigned(result));
        s_exclusiveRefused = true;
    }
    if (output)
        output->Release();
    PresentUnlockChain();
}

void PresentLeaveExclusive() {
    if (!s_exclusive)
        return;
    if (const PresentBackend* backend = PresentGetBackend()) {
        s_exclusive = false;
        return backend->leaveFullscreen(s_window);
    }
    if (IDXGISwapChain* swapChain = PresentLockChain()) {
        swapChain->SetFullscreenState(0, nullptr);
        s_exclusive = false;
        PresentMarkStale();
        PresentUnlockChain();
    }
}

// Borderless: exactly the monitor the window is on. Windowed: a client area of exactly the picture's size, in the middle
// of that monitor, once; after that it stays where the player puts it.
static void PlaceWindow(bool reframe) {
    static enum { Untouched, Borderless, Windowed } placed;
    static unsigned int width, height;
    if (!s_mode.canChangeStyle || IsIconic(s_window))
        return;
    const bool borderless = s_mode.borderless || s_exclusiveRefused;
    const bool restyle = placed != (borderless ? Borderless : Windowed);
    if (!borderless && !restyle && !reframe && width == s_mode.width && height == s_mode.height)
        return;
    if (restyle) {
        SetWindowLongA(s_window, GWL_STYLE, borderless ? WS_POPUP | WS_VISIBLE
                                                       : WS_VISIBLE | (WS_OVERLAPPEDWINDOW & ~(WS_SIZEBOX | WS_MAXIMIZEBOX)));
        SetWindowLongA(s_window, GWL_EXSTYLE, borderless ? WS_EX_APPWINDOW : WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE);
        SetWindowPos(s_window, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER | 3 /* no size, no move */);
        placed = borderless ? Borderless : Windowed;
    }
    const MONITORINFO monitor = GetMonitor();
    RECT now, client;
    GetWindowRect(s_window, &now);
    RECT to = monitor.rcMonitor;
    if (!borderless) {
        const RECT& work = monitor.rcWork;
        GetClientRect(s_window, &client);
        long w = long(s_mode.width) + (now.right - now.left) - client.right;
        long h = long(s_mode.height) + (now.bottom - now.top) - client.bottom;
        w = w < work.right - work.left ? w : work.right - work.left;
        h = h < work.bottom - work.top ? h : work.bottom - work.top;
        const bool stay = reframe && !restyle;
        to.left = stay ? now.left : work.left + (work.right - work.left - w) / 2;
        to.top = stay ? now.top : work.top + (work.bottom - work.top - h) / 2;
        to.right = to.left + w;
        to.bottom = to.top + h;
        width = s_mode.width;
        height = s_mode.height;
    }
    if (to.left != now.left || to.top != now.top || to.right != now.right || to.bottom != now.bottom)
        SetWindowPos(s_window, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER);
}

static void Apply(bool reframe) {
    static bool applying;                        // these calls send messages, which lead back here
    static unsigned int exclusiveWidth, exclusiveHeight;
    if (applying)
        return;
    applying = true;
    const bool active = GetForegroundWindow() == s_window;
    if (s_exclusive) {
        if (PresentGetBackend()) {
            if (PresentWantsExclusive() && active && (exclusiveWidth != s_mode.width || exclusiveHeight != s_mode.height))
                EnterExclusive(exclusiveWidth, exclusiveHeight);
        } else if (IDXGISwapChain* swapChain = PresentLockChain()) {
            int fullscreen = 0;
            if (swapChain->GetFullscreenState(&fullscreen, nullptr) >= 0 && !fullscreen) {  // Windows took it away
                s_exclusive = false;
                PresentMarkStale();
            } else if (PresentWantsExclusive() && active &&
                       (exclusiveWidth != s_mode.width || exclusiveHeight != s_mode.height)) {
                IDXGIOutput* output = nullptr;
                swapChain->GetContainingOutput(&output);
                SetDisplayMode(swapChain, output);
                exclusiveWidth = s_mode.width;
                exclusiveHeight = s_mode.height;
                PresentMarkStale();
                if (output)
                    output->Release();
            }
            PresentUnlockChain();
        }
        if (s_exclusive && (!PresentWantsExclusive() || !active)) {
            PresentLeaveExclusive();
            if (PresentWantsExclusive())
                ShowWindow(s_window, SW_MINIMIZE);  // it comes back when it is activated
        }
    }
    if (!s_exclusive && PresentWantsExclusive() && active)
        EnterExclusive(exclusiveWidth, exclusiveHeight);
    if (!s_exclusive && !PresentWantsExclusive())
        PlaceWindow(reframe);
    applying = false;
}

static long long Procedure(HWND window, unsigned int message, uint64 wParam, long long lParam) {
    switch (message) {
    case kApply:
        Apply(false);
        return 0;
    case kTimer:
        if (wParam != kTimerId)
            break;
        KillTimer(window, kTimerId);
        Apply(false);
        return 0;
    case kSysKeyDown:  // Alt+Enter. DXGI and the game used to take it both
        if (wParam != kEnter)
            break;
        if (!(lParam & 1 << 30) && s_toggleFullscreen)  // not a repeat
            s_toggleFullscreen();
        return 0;
    case kSysChar:
        if (wParam == kEnter)
            return 0;
        break;
    case kDpiChanged:  // only the frame's thickness changes
        if (!s_exclusive)
            Apply(true);
        return 0;
    case kActivateApp:
    case kDisplayChange:
        PostMessageA(window, kApply, 0, 0);
        break;
    }
    return CallWindowProcA(s_gameProcedure, window, message, wParam, lParam);
}

void PresentAttachWindow(HWND window, void (*toggleFullscreen)()) {
    if (s_window || !window)
        return;
    s_toggleFullscreen = toggleFullscreen;
    s_gameProcedure = reinterpret_cast<WindowProcedure*>(GetWindowLongPtrA(window, -4 /* GWLP_WNDPROC */));
    s_window = window;
    SetWindowLongPtrA(window, -4, reinterpret_cast<long long>(&Procedure));
}

void PresentSetMode(const PresentMode& mode) {
    s_mode = mode;
    PresentWindowApply();
}

void PresentSetDpiAwareness() {
    void* user32 = GetModuleHandleW(L"user32.dll");
    using SetContext = int(void* context);
    const long long contexts[] = {-4 /* per monitor, version 2 */, -3 /* per monitor */};
    if (SetContext* set = reinterpret_cast<SetContext*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")))
        for (long long context : contexts)
            if (set(reinterpret_cast<void*>(context)))
                return EnhancedLog("DPI: aware of each monitor's");
    using SetAwareness = HRESULT(int awareness);
    if (void* shcore = LoadLibraryW(L"shcore.dll"))  // Windows 8.1
        if (SetAwareness* set = reinterpret_cast<SetAwareness*>(GetProcAddress(shcore, "SetProcessDpiAwareness")))
            if (set(2) >= 0)
                return EnhancedLog("DPI: aware of each monitor's");
    using SetAware = int();
    if (SetAware* set = reinterpret_cast<SetAware*>(GetProcAddress(user32, "SetProcessDPIAware")))
        if (set())
            return EnhancedLog("DPI: aware of the main monitor's");
    EnhancedLog("DPI: could not be set; Windows may scale the picture");
}
