#include "code/platforms/windows/engineservices/input/hid/directinputdriver.h"

namespace HID {
// P0021 (B0019). 1800992D0
// A device that is lost is only marked as gone. The others are read on in the same frame and keep their ids, and nothing
// is enumerated here: Windows tells when a device comes (PC_DeviceChange 1819A7590), and EnumDevicesCallback then sets up
// the same object again.
void DirectInputDriver::Update(float deltaTime, EventHandler* eventHandler) {
    if (!m_directInput)
        return;
    m_connectedDeviceCount = 0;
    m_deviceCount = GetFoundDeviceCount();
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (!device || !device->IsConnected())
            continue;
        if (!device->m_isConnectionNotified) {
            eventHandler->DeviceConnectedNotification(i + 1, nullptr);
            device->m_isConnectionNotified = true;
        }
        if (device->Acquire(m_window, m_isMouseAcquired))
            device->Update(deltaTime);
        else if (device->IsConnected())
            device->UpdateIdle(deltaTime);
        if (device->IsConnected()) {
            ++m_connectedDeviceCount;
        } else {
            device->ResetState(false);
            eventHandler->DeviceDisconnectedNotification(i + 1, nullptr);
        }
    }
}

// P0021 (B0022). 1800966D0
bool DirectInputDriver::IsGameController(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device && device->GetType() == DEVICE_TYPE_GAME_CONTROLLER;
}
}  // namespace HID
