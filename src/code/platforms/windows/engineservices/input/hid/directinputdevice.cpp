// HID::DirectInputDevice. The original's symbols carry no path for this file: this one is ours.
#include "code/platforms/windows/engineservices/input/hid/directinputdevice.h"
#include "code/core/mem/memmng.h"

int swprintf(WCHAR* out, uint64 size, const WCHAR* format, ...) __asm__("swprintf");

// 182CCCDD0  A static of GetInstanceName in the original, hence its symbol.
DIDEVICEINSTANCEW DeviceInfo __asm__("?DeviceInfo@?4??GetInstanceName@DirectInputDevice@HID@@QEBAPEBGXZ@4UDIDEVICEINSTANCEW@@A");

namespace HID {
// 180094F30
DirectInputDevice::DirectInputDevice(const GUID& instanceGuid, const GUID& productGuid, unsigned char deviceType)
    : m_instanceGuid(instanceGuid), m_productGuid(productGuid), m_device(nullptr), m_currentFrame(0), m_idleTime(0.0f),
      m_isValid(false), m_isConnectionNotified(false), m_isAcquired(false) {
    memset(m_inputNames, 0, sizeof(m_inputNames));
    switch (deviceType) {
    case DI8DEVTYPE_JOYSTICK:
    case DI8DEVTYPE_FLIGHT:
        m_subType = DEVICE_SUB_TYPE_FLIGHT_STICK;
        break;
    case DI8DEVTYPE_GAMEPAD:
        m_subType = DEVICE_SUB_TYPE_GAMEPAD;
        break;
    case DI8DEVTYPE_DRIVING:
        m_subType = DEVICE_SUB_TYPE_WHEEL;
        break;
    default:
        m_subType = DEVICE_SUB_TYPE_DEFAULT;
        break;
    }
}

// 180098C50
DirectInputDevice::~DirectInputDevice() {
    if (m_device) {
        if (m_isAcquired)
            m_device->Unacquire();
        m_device->Release();
        m_device = nullptr;
    }
    for (WCHAR*& name : m_inputNames) {
        CMemMng::NFree(name);
        name = nullptr;
    }
}

// 180095040
bool DirectInputDevice::Setup(IDirectInput8W* directInput) {
    if (!directInput)
        return false;
    if (!m_device) {
        HRESULT result = directInput->CreateDevice(reinterpret_cast<const _GUID&>(m_instanceGuid), &m_device, nullptr);
        if (result < 0 || !m_device) {
            m_device = nullptr;
            return false;
        }
    }
    ResetState(true);
    m_isConnectionNotified = false;
    return true;
}

// 1800950D0
DeviceSubType DirectInputDevice::GetSubType() const { return m_subType; }

// 180098D20
bool DirectInputDevice::Acquire(HWND, bool) {
    if (m_device) {
        HRESULT result = m_device->Acquire();
        if (result >= 0) {
            m_isAcquired = true;
            return true;
        }
        UpdateStatus(result);
    }
    return false;
}

// 1800950E0
void DirectInputDevice::Unacquire(HWND window, bool) {
    if (m_isAcquired && !window) {
        if (m_device)
            m_device->Unacquire();
        m_isAcquired = false;
    }
}

// 180095120
void DirectInputDevice::UpdateStatus(long result) {
    if (result >= 0)
        return;
    switch (result) {
    case E_PENDING:
    case DIERR_OTHERAPPHASPRIO:
    case DIERR_NOTACQUIRED:
    case DIERR_INPUTLOST:
        break;
    default:  // gone
        m_device->Release();
        m_device = nullptr;
        m_isValid = false;
        break;
    }
    m_isAcquired = false;
}

// 180095180
bool DirectInputDevice::Update(float deltaTime) {
    if (!m_isAcquired || !m_device)
        return false;
    m_device->Poll();
    uint32 frame = m_currentFrame ^ 1;
    long result = UpdateDeviceState(frame);
    if (result < 0) {
        UpdateStatus(result);
        return false;
    }
    m_currentFrame = frame;
    if (IsIdle())
        m_idleTime += deltaTime;
    else
        m_idleTime = 0.0f;
    return true;
}

// 180098CD0
const WCHAR* DirectInputDevice::GetInputName(unsigned char inputIndex) {
    if (!m_inputNames[inputIndex])
        m_inputNames[inputIndex] = DuplicateString(_GetInputName(inputIndex));
    const WCHAR* name = m_inputNames[inputIndex];
    return name ? name : FC4_WIDE("");
}

// 18009B340
void DirectInputDevice::PreCacheInputNames(uint64 count) {
    for (uint64 i = 0; i < count; ++i) {
        CMemMng::NFree(m_inputNames[i]);
        m_inputNames[i] = nullptr;
        GetInputName(static_cast<unsigned char>(i));
    }
}

// 180095250
const WCHAR* DirectInputDevice::GetInstanceName() const {
    if (!m_device)
        return FC4_WIDE("");
    DeviceInfo.dwSize = sizeof(DeviceInfo);
    if (m_device->GetDeviceInfo(&DeviceInfo) < 0)
        return FC4_WIDE("");
    return DeviceInfo.tszInstanceName;
}

// 1800952A0
HWND DirectInputDevice::GetMasterWindow(HWND window) {
    while (window && GetWindowLongA(window, GWL_STYLE) & WS_CHILD)
        window = GetParent(window);
    return window;
}

// 180095430  Copies a name with its first number replaced by `number`, or by itself plus 1 when `number` is negative:
// "Button 0" becomes "Button 1". What comes before the number isn't checked against `size`.
void DirectInputDevice::FixDirectInputButtonIndex(WCHAR* out, uint64 size, const WCHAR* name, long number) {
    WCHAR* to = out;
    int found = 0;
    bool hasNumber = false;
    for (; *name; ++name) {
        unsigned short digit = static_cast<unsigned short>(*name - '0');
        if (digit <= 9) {
            found = found * 10 + (*name - '0');
            hasNumber = true;
        } else if (hasNumber) {
            break;
        } else {
            *to++ = *name;
        }
    }
    if (!hasNumber) {
        *to = 0;
        return;
    }
    if (number < 0)
        number = found + 1;
    to += swprintf(to, out + size - 1 - to, FC4_WIDE("%d"), number);
    CopyString(to, out + size - 1 - to, name);
}
}  // namespace HID
