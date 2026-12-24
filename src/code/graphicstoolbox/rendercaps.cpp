// The monitor's size and the choice of a mode. Not here yet: FetchCaps (18018B720) and DetectAvailableResolutions
// (18018B1F0), which fill the lists from systemdetection64.dll.
#include "code/graphicstoolbox/rendercaps.h"
#include "external/microsoft/win32.h"

FC4_CRT HWND GetActiveWindow();

// 180178B00
void CRenderCaps::DetectDesktopMonitorResolution() {
    MONITORINFO monitor;
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoA(MonitorFromWindow(GetActiveWindow(), MONITOR_DEFAULTTONEAREST), &monitor);
    ms_monitorResolutionY = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
    ms_monitorResolutionX = monitor.rcMonitor.right - monitor.rcMonitor.left;
}

// 180178B60
unsigned int CRenderCaps::DesktopMonitorResolutionX() { return ms_monitorResolutionX; }

// 180178B70
unsigned int CRenderCaps::DesktopMonitorResolutionY() { return ms_monitorResolutionY; }

// 18017EBB0
void CRenderCaps::ValidateResolutions(uint32 width, uint32 height) {
    CRenderConfig* config = CRenderConfig::GetInstance();
    const CRenderCapsDisplayMode* modes = static_cast<CRenderCapsDisplayMode*>(m_lists[0].m_data);
    const uint32 count = m_lists[0].m_size;
    for (uint32 i = 0; i < count; ++i) {
        if (width == modes[i].m_width && height == modes[i].m_height) {
            const CRenderConfig::EAspectRatio aspectRatio = modes[i].m_aspectRatio;
            if (aspectRatio == config->m_aspectRatio ||
                (!config->m_aspectRatio && aspectRatio == *static_cast<CRenderConfig::EAspectRatio*>(m_lists[1].m_data)))
                return;
            config->m_aspectRatio = aspectRatio;
            break;
        }
    }

    // The nearest one that isn't wider
    uint32 nearest = 0, nearestDistance = ~0u;
    for (uint32 i = 0; i < count; ++i) {
        const uint32 dx = width - modes[i].m_width, dy = height - modes[i].m_height;
        if (modes[i].m_width <= width && dy * dy + dx * dx < nearestDistance) {
            nearest = i;
            nearestDistance = dy * dy + dx * dx;
        }
    }
    config->m_resolutionX = modes[nearest].m_width;
    config->m_resolutionY = modes[nearest].m_height;
    config->m_aspectRatio = modes[nearest].m_aspectRatio;
}
