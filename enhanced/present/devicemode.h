// The window mode as the engine's device has it, for both renderers.
#pragma once

namespace Device3D {
class CRenderDeviceD3D11;

void ApplyMode(CRenderDeviceD3D11& device);  // hands the device's mode to the window's thread
void ChangeFullscreen(CRenderDeviceD3D11& device, bool fullscreen);
void ToggleFullscreen();  // Alt+Enter
}  // namespace Device3D
