// The window and the frame's start with Vulkan: what enhanced/present asks of a renderer that isn't Direct3D's
// (docs/presentation.md, docs/vulkan.md). Window modes, Alt+Enter and focus are handled there for both.
#include "present/present.h"
#include "present/reflex.h"
#include "runtime/settings.h"
#include "vulkan/engine/engine.h"

extern "C" {
__declspec(dllimport) long ChangeDisplaySettingsExA(const char* device, DEVMODEA* mode, HWND window,
                                                    unsigned long flags, void* parameter);
__declspec(dllimport) int GetWindowRect(HWND window, RECT* rect);
}

static const uint32 kModeSize = 0x180000, kModeRate = 0x400000;  // DM_PELSWIDTH | DM_PELSHEIGHT, DM_DISPLAYFREQUENCY
static const uint32 kOnlyWhileRunning = 4;                       // CDS_FULLSCREEN: Windows takes it back by itself

struct DisplayMode : DEVMODEA {
    uint32& Fields() { return *reinterpret_cast<uint32*>(reinterpret_cast<unsigned char*>(this) + 0x48); }
    uint32 BitsPerPixel() const {
        return *reinterpret_cast<const uint32*>(reinterpret_cast<const unsigned char*>(this) + 0x68);
    }
    uint32& Rate() { return *reinterpret_cast<uint32*>(reinterpret_cast<unsigned char*>(this) + 0x78); }
};

// The mode of this size with the rate nearest to `refresh_rate`, or the highest for 0.
static bool PickMode(const char* device, uint32 width, uint32 height, DisplayMode& best) {
    bool found = false;
    for (uint32 i = 0;; ++i) {
        DisplayMode mode = {};
        mode.dmSize = sizeof(DEVMODEA);
        if (!EnumDisplaySettingsA(device, i, &mode))
            return found;
        if (mode.dmPelsWidth != width || mode.dmPelsHeight != height || mode.BitsPerPixel() < 32)
            continue;
        const int wanted = g_settings.refresh_rate, rate = mode.Rate(), other = found ? best.Rate() : 0;
        const int distance = wanted > rate ? wanted - rate : rate - wanted,
                  otherDistance = wanted > other ? wanted - other : other - wanted;
        if (!found || (wanted ? distance < otherDistance : rate > other))
            best = mode;
        found = true;
    }
}

// The window's own look and place, for when it leaves full screen.
static struct {
    bool isSaved;
    long style, exStyle;
    RECT rect;
    char device[32];
} s_before;

struct MonitorInfo {  // MONITORINFOEXA
    MONITORINFO info;
    char device[32];
};

static bool EnterFullscreen(HWND window, unsigned int width, unsigned int height) {
    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MonitorInfo info = {};
    info.info.cbSize = sizeof(info);
    if (!GetMonitorInfoA(monitor, &info.info))
        return false;
    if (!s_before.isSaved) {
        s_before.isSaved = true;
        s_before.style = GetWindowLongA(window, GWL_STYLE);
        s_before.exStyle = GetWindowLongA(window, GWL_EXSTYLE);
        GetWindowRect(window, &s_before.rect);
        memcpy(s_before.device, info.device, sizeof(s_before.device));
    }
    DisplayMode mode = {};
    const RECT& now = info.info.rcMonitor;
    // A size the monitor doesn't have is drawn as asked and stretched to the desktop's
    if (PickMode(info.device, width, height, mode) ||
        PickMode(info.device, now.right - now.left, now.bottom - now.top, mode)) {
        mode.Fields() = kModeSize | kModeRate;
        const long result = ChangeDisplaySettingsExA(info.device, &mode, nullptr, kOnlyWhileRunning, nullptr);
        EnhancedLog("full screen, width", mode.dmPelsWidth);
        EnhancedLog("  height", mode.dmPelsHeight);
        EnhancedLog("  refresh rate", mode.Rate());
        if (result)
            EnhancedLog("  refused; the monitor stays as it is:", static_cast<unsigned int>(result));
    }
    GetMonitorInfoA(monitor, &info.info);
    SetWindowLongA(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongA(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowPos(window, nullptr, now.left, now.top, now.right - now.left, now.bottom - now.top,
                 SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    GfxVk_SetFullscreen(monitor);  // the swap chain follows at the next present
    return true;
}

static void LeaveFullscreen(HWND window) {
    GfxVk_SetFullscreen(nullptr);
    if (!s_before.isSaved)
        return;
    s_before.isSaved = false;
    ChangeDisplaySettingsExA(s_before.device, nullptr, nullptr, 0, nullptr);
    SetWindowLongA(window, GWL_STYLE, s_before.style);
    SetWindowLongA(window, GWL_EXSTYLE, s_before.exStyle);
    const RECT& rect = s_before.rect;
    SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
}

// The engine thread, at the start of a frame: until the display has what was presented.
static void WaitForPresents() {
    // A display that takes nothing (off, unplugged) costs one wait. After that nothing is waited for until it does
    // again.
    static bool isLost;
    isLost = !GfxVk_WaitForPresents(isLost ? 0 : 250);
}

static int SetReflexMode(bool on, bool boost) {
    GfxVk_SetLatencyMode(on, boost);
    return 0;
}
static void MarkReflex(EReflexMarker marker, unsigned long long frame) {
    GfxVk_LatencyMarker(marker, frame);
}

void VulkanAttachPresentation() {
    static const PresentBackend backend = {WaitForPresents, EnterFullscreen, LeaveFullscreen};
    PresentUseBackend(&backend);
    EnhancedLog(gfxVk.presentWait ? "frames wait for the display (VK_KHR_present_wait), one queued"
                                  : "frames wait for the GPU, one queued");
    if (gfxVk.lowLatency2)
        EnhancedReflexInitialize(ReflexDriver{SetReflexMode, GfxVk_LatencySleep, MarkReflex});
    else if (g_settings.reflex)
        EnhancedLog("Reflex: the driver has no VK_NV_low_latency2");
}
