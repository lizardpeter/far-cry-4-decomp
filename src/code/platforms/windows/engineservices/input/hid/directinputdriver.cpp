// HID::DirectInputDriver. The original's symbols carry no path for this file: this one is ours. Not here yet: the
// constructor, the destructor and CreateJoystickDevice, whose table maps 38 known pads.
#include "code/platforms/windows/engineservices/input/hid/directinputdriver.h"
#include "code/engineservices/input/hid/hidinputmanager.h"
#include "code/platforms/windows/engineservices/input/hid/directinputjoystick.h"
#include "code/platforms/windows/engineservices/input/hid/directinputkeyboard.h"
#include "code/platforms/windows/engineservices/input/hid/directinputmouse.h"

FC4_CRT int _wcslwr_s(WCHAR* string, uint64 size);
FC4_CRT int wcsncmp(const WCHAR* a, const WCHAR* b, uint64 count);
template <uint64 N> int swprintf_s(WCHAR (&out)[N], const WCHAR* format, ...);

namespace HID {
// 1800992D0  Every device's states are swapped once a frame, read or not. One device lost ends the update: all are
// enumerated again, and those after it keep their old state for this frame.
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
        ++m_connectedDeviceCount;
        if (device->Acquire(m_window, m_isMouseAcquired)) {
            if (device->Update(deltaTime) || device->IsConnected())
                continue;
        } else if (device->IsConnected()) {
            device->UpdateIdle(deltaTime);
            continue;
        }
        --m_connectedDeviceCount;
        eventHandler->DeviceDisconnectedNotification(i + 1, nullptr);
        OnDisconnectDevice();
        return;
    }
}

// 1800963F0
unsigned short DirectInputDriver::GetDeviceCount() const { return m_connectedDeviceCount; }

// The inlined PushBack of ndVector<uint32>, which the original has nowhere out of line. Ours.
struct DeviceIds : ndVector<uint32> {
    __forceinline void Add(uint32 id) { *MoreItems(End(), 1) = id; }
};

// 1800A1DA0
void DirectInputDriver::GetAllDeviceIds(ndVector<uint32>& deviceIds) const {
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (device && device->IsConnected())
            static_cast<DeviceIds&>(deviceIds).Add(i + 1);
    }
}

// 180096400
DeviceType DirectInputDriver::GetDeviceType(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetType() : DEVICE_TYPE_UNKNOWN;
}

// 180096440
DeviceSubType DirectInputDriver::GetDeviceSubType(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetSubType() : DEVICE_SUB_TYPE_DEFAULT;
}

// 180096480
DeviceSpecificType DirectInputDriver::GetDeviceSpecificType(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetSpecificType() : DEVICE_SPECIFIC_TYPE_INVALID;
}

// 1800964C0
const GUID& DirectInputDriver::GetDeviceGUID(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->m_instanceGuid : GUID::Null;
}

// 180096500
const GUID& DirectInputDriver::GetDeviceProductGUID(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->m_productGuid : GUID::Null;
}

// 180096540
const WCHAR* DirectInputDriver::GetDeviceName(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetInstanceName() : FC4_WIDE("");
}

// 180096580
float DirectInputDriver::GetDeviceIdleTime(uint32 deviceId) const {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->m_idleTime : -1.0f;
}

// 1800965C0
unsigned char DirectInputDriver::GetInputCount(uint32 deviceId) {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetInputCount() : 0;
}

// 180096600
InputType DirectInputDriver::GetInputType(uint32 deviceId, unsigned char inputIndex) {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetInputType(inputIndex) : INPUT_TYPE_INVALID;
}

// 180099470
float DirectInputDriver::GetInputValue(uint32 deviceId, unsigned char inputIndex) {
    return GetInputValue(deviceId, inputIndex, FI_CURRENT_FRAME);
}

// 1800994C0
const WCHAR* DirectInputDriver::GetInputName(uint32 deviceId, unsigned char inputIndex) {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetInputName(inputIndex) : FC4_WIDE("");
}

// 180096640
long DirectInputDriver::GetInputIndex(uint32 deviceId, SpecificInput specificInput) {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetInputIndex(specificInput) : -1;
}

// 180096680
long DirectInputDriver::GetLowLevelInputIndex(uint32 deviceId, unsigned char inputIndex) {
    DirectInputDevice* device = GetDevice(deviceId);
    return device ? device->GetLowLevelInputIndex(inputIndex) : -1;
}

// 18009B6F0
bool DirectInputDriver::IsButtonDown(uint32 deviceId, unsigned char inputIndex, TestMode testMode, FrameIndex frame) {
    DirectInputDevice* device = GetDevice(deviceId);
    float threshold = device ? device->GetInputAnalogThreshold(inputIndex) : 0.0f;
    switch (testMode) {
    case TM_ABSOLUTE:
        return __builtin_fabsf(GetInputValue(deviceId, inputIndex, frame)) >= threshold;
    case TM_NEGATIVE:
        return GetInputValue(deviceId, inputIndex, frame) <= -threshold;
    case TM_POSITIVE:
        return GetInputValue(deviceId, inputIndex, frame) >= threshold;
    }
    return false;
}

// 1800966D0  True for keyboards and mice too.
bool DirectInputDriver::IsGameController(uint32 deviceId) const { return GetDevice(deviceId) != nullptr; }

// 180096710
void DirectInputDriver::ClearDeviceInput(uint32 deviceId) {
    if (DirectInputDevice* device = GetDevice(deviceId))
        device->ResetState(false);
}

// 1800BA240
void DirectInputDriver::ScanDevices() {
    if (m_scanThread)
        SetEvent(m_scanEvent);
    else
        EnumerateDevices();
}

// 1800961A0
void DirectInputDriver::AcquireDevices(void* window) {
    if (window && IsWindow(static_cast<HWND>(window)))
        m_window = static_cast<HWND>(window);
}

// 1800961E0
void DirectInputDriver::AcquireMouse() { m_isMouseAcquired = true; }

// 1800961F0
void DirectInputDriver::UnacquireDevices() {
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (device && device->GetType() != DEVICE_TYPE_GAME_CONTROLLER)
            device->Unacquire(nullptr, false);
    }
    m_window = nullptr;
}

// 180096290
void DirectInputDriver::UnacquireMouse() {
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (device && device->GetType() != DEVICE_TYPE_GAME_CONTROLLER)
            device->Unacquire(m_window, false);
    }
    m_isMouseAcquired = false;
}

// 180096320
bool DirectInputDriver::IsMouseCaptured() const {
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (device && device->IsMouseCaptured())
            return true;
    }
    return false;
}

// 180096380
void DirectInputDriver::SetMouseExclusive(bool exclusive, void* window) {
    for (unsigned short i = 0; i < m_deviceCount; ++i) {
        if (DirectInputDevice* device = m_devices[i])
            device->SetMouseExclusive(exclusive, static_cast<HWND>(window));
    }
}

// 180096890
bool DirectInputDriver::HasThereBeenAnyKeyInput() {
    unsigned short count = GetFoundDeviceCount();
    for (unsigned short i = 0; i < count; ++i) {
        if (m_devices[i]->HasThereBeenAnyKeyInput())
            return true;
    }
    return false;
}

// 180096760
void DirectInputDriver::ReleaseDevices() {
    unsigned short count = GetFoundDeviceCount();
    SetFoundDeviceCount(0);
    m_deviceCount = 0;
    for (unsigned short i = 0; i < count; ++i) {
        delete m_devices[i];
        m_devices[i] = nullptr;
    }
}

// 180096810
void DirectInputDriver::OnDisconnectDevice() {
    m_enumeratedDeviceCount = 0;
    DirectInputGameController::ResetNextGameControllerIndex();
    ReleaseDevices();
    ScanDevices();
    m_deviceCount = m_connectedDeviceCount = GetFoundDeviceCount();
    InputManager::s_IsReloadingHIDFileNeeded = true;
}

// 1800B8A40
int DirectInputDriver::EnumDevicesCallback(const DIDEVICEINSTANCEW* instance, void* driver) {
    return driver ? static_cast<DirectInputDriver*>(driver)->EnumDevicesCallback(instance) : DIENUM_STOP;
}

// 1800B82B0  Notes the device's path, and tells whether XInput has it: Windows names those "ig_00", "ig_01" and so on.
// The device is never released.
bool DirectInputDriver::IsXInputDevice(const _GUID& productGuid) {
    IDirectInputDevice8W* device = nullptr;
    if (m_directInput->CreateDevice(productGuid, &device, nullptr) < 0)
        return false;
    DIPROPDWORD ids;
    ids.diph.dwSize = sizeof(ids);
    ids.diph.dwHeaderSize = sizeof(ids.diph);
    ids.diph.dwObj = 0;
    ids.diph.dwHow = 0;
    device->GetProperty(*reinterpret_cast<const _GUID*>(DIPROP_VIDPID), &ids);
    DIPROPGUIDANDPATH path;
    memset(&path, 0, sizeof(path));
    path.diph.dwSize = sizeof(path);
    path.diph.dwHeaderSize = sizeof(path.diph);
    path.diph.dwObj = 0;
    path.diph.dwHow = 0;
    device->GetProperty(*reinterpret_cast<const _GUID*>(DIPROP_GUIDANDPATH), &path);
    m_devicePaths.Insert(path.wszPath);
    _wcslwr_s(path.wszPath, 260);
    WCHAR xInputPath[64];
    int length = swprintf_s(xInputPath, FC4_WIDE("\\\\?\\hid#vid_%04x&pid_%04x&ig_0"), ids.dwData & 0xffff,
                            ids.dwData >> 16);
    return wcsncmp(path.wszPath, xInputPath, length) == 0;
}

// 1800B86F0
int DirectInputDriver::EnumDevicesCallback(const DIDEVICEINSTANCEW* instance) {
    if (!instance)
        return DIENUM_STOP;
    unsigned char type = static_cast<unsigned char>(instance->dwDevType);
    switch (type) {
    case DI8DEVTYPE_JOYSTICK:
    case DI8DEVTYPE_GAMEPAD:
    case DI8DEVTYPE_DRIVING:
    case DI8DEVTYPE_FLIGHT:
    case DI8DEVTYPE_1STPERSON:
    case DI8DEVTYPE_SUPPLEMENTAL: {
        if (IsXInputDevice(instance->guidProduct)) {
            ++m_xInputDeviceCount;
            return DIENUM_CONTINUE;
        }
        GUID orbisGamepad;  // the PS4 pad has a driver of its own
        orbisGamepad.Setup("05C4054C-0000-0000-0000-504944564944");
        if (GUID(instance->guidProduct).IsEqual(orbisGamepad)) {
            ++m_orbisDeviceCount;
            return DIENUM_CONTINUE;
        }
        break;
    }
    case DI8DEVTYPE_MOUSE:
    case DI8DEVTYPE_KEYBOARD:
    case DI8DEVTYPE_SCREENPOINTER:
        break;
    default:
        return DIENUM_CONTINUE;
    }

    for (unsigned short i = 0; i < m_enumeratedDeviceCount; ++i) {
        DirectInputDevice* device = m_devices[i];
        if (device->m_instanceGuid.IsEqual(GUID(instance->guidInstance))) {
            if (!device->IsConnected())
                device->Setup(m_directInput);
            return DIENUM_CONTINUE;
        }
    }
    if (m_enumeratedDeviceCount >= MAX_DEVICES)
        return DIENUM_STOP;

    DirectInputDevice* device;
    switch (type) {
    case DI8DEVTYPE_MOUSE:
    case DI8DEVTYPE_SCREENPOINTER:
        device = new DirectInputMouse(instance->guidInstance, instance->guidProduct, type);
        break;
    case DI8DEVTYPE_KEYBOARD:
        device = new DirectInputKeyboard(instance->guidInstance, instance->guidProduct, type);
        break;
    default:
        device = CreateJoystickDevice(instance->guidInstance, instance->guidProduct, type);
        break;
    }
    if (!device)
        return DIENUM_STOP;
    device->Setup(m_directInput);
    m_devices[m_enumeratedDeviceCount++] = device;
    return DIENUM_CONTINUE;
}

// 1800B8D00
__declspec(noinline) void DirectInputDriver::EnumerateDevices() {  // called, not expanded, by the original too
    m_xInputDeviceCount = 0;
    m_orbisDeviceCount = 0;
    if (!m_directInput)
        return;
    m_devicePaths.Clear();
    m_directInput->EnumDevices(0, EnumDevicesCallback, this, DIEDFL_ATTACHEDONLY);
    SetFoundDeviceCount(m_enumeratedDeviceCount);
}
}  // namespace HID
