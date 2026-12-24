#include "code/graphicstoolbox/rendercaps.h"
#include "code/graphicstoolbox/device3d/device3d.h"
#include "external/microsoft/win32.h"
#include "present/present.h"
#include "runtime/enhanced.h"

FC4_CRT HWND GetActiveWindow();
FC4_ORIGINAL(void, OriginalDetectAvailableResolutions,
             "?DetectAvailableResolutions@CRenderCaps@@IEAAXAEBVCPlatformContext@@@Z", CRenderCaps* self,
             const CPlatformContext& context);

// P0046. 180178B00, before the first window is made
// In the monitor's own pixels: the original isn't aware of DPI, so with scaling Windows gave it a smaller monitor and
// stretched its picture.
void CRenderCaps::DetectDesktopMonitorResolution() {
    static bool isAware;
    if (!isAware) {
        isAware = true;
        PresentSetDpiAwareness();
    }
    MONITORINFO monitor;
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoA(MonitorFromWindow(GetActiveWindow(), MONITOR_DEFAULTTONEAREST), &monitor)) {
        ms_monitorResolutionX = monitor.rcMonitor.right - monitor.rcMonitor.left;
        ms_monitorResolutionY = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
    }
}

// P0046. 18018B1F0
// The original ends by taking the largest width and the largest height of any mode for the monitor's: a size that
// drivers offer above the monitor's own, or no size at all.
void CRenderCaps::DetectAvailableResolutions(const CPlatformContext& context) {
    OriginalDetectAvailableResolutions(this, context);
    DetectDesktopMonitorResolution();
    if (ms_monitorResolutionY)
        const_cast<CPlatformContext&>(context).m_aspectRatio =
            static_cast<float>(ms_monitorResolutionX) / static_cast<float>(ms_monitorResolutionY);
}

enum ERenderCapsScore : int;
bool FetchOptimalResolution(unsigned int& width, unsigned int& height, ERenderCapsScore score) __asm__(
    "?FetchOptimalResolution@?A0x660451b2@@YA_NAEAI0W4ERenderCapsScore@@@Z");

// P0047. 1819AAD10, the resolution of a new profile
// The monitor's own. The original looked for one with 0.5 to 2.3 million pixels, by a score for the graphics card.
bool FetchOptimalResolution(unsigned int& width, unsigned int& height, ERenderCapsScore) {
    width = CRenderCaps::GetMonitorResolutionX();
    height = CRenderCaps::GetMonitorResolutionY();
    return width != 0 && height != 0;
}
