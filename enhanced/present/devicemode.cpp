#include "present/devicemode.h"
#include "code/graphicstoolbox/config/renderconfig.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"
#include "present/present.h"

namespace Device3D {
static const uint32 wmToggledFullscreen = 0x793;  // to the game's window procedure; wParam: whether it is full screen now

void ApplyMode(CRenderDeviceD3D11& device) {
    PresentMode mode;
    mode.exclusive = device.m_isInFullscreen;
    mode.borderless = CRenderConfig::GetInstance()->m_borderless != 0;
    mode.canChangeStyle = device.m_canChangeWindowStyle && !device.m_useWindowSize;
    mode.width = device.m_videoMode.iWidth;
    mode.height = device.m_videoMode.iHeight;
    PresentSetMode(mode);
}

void ChangeFullscreen(CRenderDeviceD3D11& device, bool fullscreen) {
    if (device.m_isInFullscreen != fullscreen) {
        device.m_isInFullscreen = fullscreen;
        if (device.m_mainWindow)
            PostMessageA(device.m_mainWindow, wmToggledFullscreen, fullscreen, 0);
    }
    ApplyMode(device);
}

void ToggleFullscreen() {
    CRenderDeviceD3D11* device = CRenderDeviceD3D11::GetInstance();
    if (!device || device->m_useWindowSize)
        return;
    const bool fullscreen = !device->m_isInFullscreen;
    CRenderConfig::GetInstance()->m_startFullscreen = fullscreen;
    ChangeFullscreen(*device, fullscreen);
}
}  // namespace Device3D
