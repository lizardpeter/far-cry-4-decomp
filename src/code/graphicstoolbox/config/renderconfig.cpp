// The window's mode and size only.
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/graphicstoolbox/rendercaps.h"

// 18011F240
CRenderConfig::EWindowMode CRenderConfig::GetWindowMode() const {
    if (m_startFullscreen)
        return FullScreen;
    return m_borderless ? Borderless : Windowed;
}

// 18011F260
void CRenderConfig::SetWindowMode(EWindowMode mode) {
    if (mode == FullScreen) {
        m_startFullscreen = 1;
    } else {
        m_startFullscreen = 0;
        m_borderless = mode == Borderless;
    }
}

// 18011F2B0
uint32 CRenderConfig::GetWindowResolutionX() const {
    return GetWindowMode() == Borderless ? CRenderCaps::DesktopMonitorResolutionX() : m_resolutionX;
}

// 18011F2D0
uint32 CRenderConfig::GetWindowResolutionY() const {
    return GetWindowMode() == Borderless ? CRenderCaps::DesktopMonitorResolutionY() : m_resolutionY;
}
