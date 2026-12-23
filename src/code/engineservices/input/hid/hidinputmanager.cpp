// code/engineservices/input/hid/hidinputmanager.cpp (partial). Not here yet: construction, device lists and rumble.
#include "code/engineservices/input/hid/hidinputmanager.h"

// 182CCDAC0  A static of GetKeyboardCharacters in the original, hence its symbol.
WCHAR Characters[HID::InputManager::KEYBOARD_CHARACTERS_MAX_COUNT + 1] __asm__(
    "?Characters@?1??GetKeyboardCharacters@InputManager@HID@@UEAAPEBGXZ@4PAGA");

namespace HID {
// 180096A40  hidinputmanager.cpp:114
InputManager* InputManager::GetInstance() { return ms_instance; }

// 18009DB20  hidinputmanager.cpp:228
void InputManager::Update(float deltaTime) {
    uint32 driverCount = m_inputDriversList.Size();
    int deviceCount = 0;
    m_CurrentDriverIndex = 0;
    m_HasFocus = m_FocusCaptured;
    m_AbsoluteTime += deltaTime;
    for (; m_CurrentDriverIndex < driverCount; ++m_CurrentDriverIndex) {
        m_inputDriversList[m_CurrentDriverIndex]->Update(deltaTime, this);
        deviceCount += m_inputDriversList[m_CurrentDriverIndex]->GetDeviceCount();
    }
    if (deviceCount > 0)
        m_BackupIdleTime = 0.0f;
    else
        m_BackupIdleTime += deltaTime;
}

// 180096A50  hidinputmanager.cpp:339, shared with DeviceDisconnectedNotification
void InputManager::DeviceConnectedNotification(uint32, InputDriver*) { s_IsReloadingHIDFileNeeded = true; }
void InputManager::DeviceDisconnectedNotification(uint32, InputDriver*) { s_IsReloadingHIDFileNeeded = true; }

// 18009DC10  hidinputmanager.cpp:511
DeviceType InputManager::GetDeviceType(CInputDeviceHandle handle) const {
    InputDriver* driver = GetInputDriver(handle);
    return driver ? driver->GetDeviceType(handle.m_inputDeviceId) : DEVICE_TYPE_INVALID;
}

// 18009DC40  hidinputmanager.cpp:521
DeviceSubType InputManager::GetDeviceSubType(CInputDeviceHandle handle) const {
    InputDriver* driver = GetInputDriver(handle);
    return driver ? driver->GetDeviceSubType(handle.m_inputDeviceId) : DEVICE_SUB_TYPE_INVALID;
}

// 18009DC70  hidinputmanager.cpp:531
DeviceSpecificType InputManager::GetDeviceSpecificType(CInputDeviceHandle handle) const {
    InputDriver* driver = GetInputDriver(handle);
    return driver ? driver->GetDeviceSpecificType(handle.m_inputDeviceId) : DEVICE_SPECIFIC_TYPE_INVALID;
}

// 18009DCA0  hidinputmanager.cpp:645  Of the device used last.
float InputManager::GetDeviceIdleTime() const {
    InputDriver* driver = GetInputDriver(m_lastUsedDeviceHandle);
    return driver ? driver->GetDeviceIdleTime(m_lastUsedDeviceHandle.m_inputDeviceId) : -1.0f;
}

// 18009DCE0  hidinputmanager.cpp:744
bool InputManager::IsButtonDown(CInputDeviceHandle handle, unsigned char inputIndex, InputDriver::TestMode testMode) {
    InputDriver* driver = GetInputDriver(handle);
    if (!driver || !driver->IsButtonDown(handle.m_inputDeviceId, inputIndex, testMode, InputDriver::FI_CURRENT_FRAME))
        return false;
    UpdateLastUsedDeviceHandle(handle);
    return true;
}

// 18009DD60  hidinputmanager.cpp:754
bool InputManager::IsButtonPressed(CInputDeviceHandle handle, unsigned char inputIndex, InputDriver::TestMode testMode) {
    InputDriver* driver = GetInputDriver(handle);
    if (!driver || driver->IsButtonDown(handle.m_inputDeviceId, inputIndex, testMode, InputDriver::FI_PREVIOUS_FRAME) ||
        !driver->IsButtonDown(handle.m_inputDeviceId, inputIndex, testMode, InputDriver::FI_CURRENT_FRAME))
        return false;
    UpdateLastUsedDeviceHandle(handle);
    return true;
}

// 18009DE10  hidinputmanager.cpp:764
bool InputManager::IsButtonReleased(CInputDeviceHandle handle, unsigned char inputIndex,
                                    InputDriver::TestMode testMode) {
    InputDriver* driver = GetInputDriver(handle);
    if (!driver || !driver->IsButtonDown(handle.m_inputDeviceId, inputIndex, testMode, InputDriver::FI_PREVIOUS_FRAME) ||
        driver->IsButtonDown(handle.m_inputDeviceId, inputIndex, testMode, InputDriver::FI_CURRENT_FRAME))
        return false;
    UpdateLastUsedDeviceHandle(handle);
    return true;
}

// 180099640  The rumble moves to the device used last.
void InputManager::UpdateLastUsedDeviceHandle(CInputDeviceHandle handle) {
    if (m_lastUsedDeviceHandle.m_inputDeviceId == handle.m_inputDeviceId &&
        m_lastUsedDeviceHandle.m_driverIndex == handle.m_driverIndex)
        return;
    m_inputDriversList[static_cast<unsigned short>(m_lastUsedDeviceHandle.m_driverIndex)]->SwitchOffRumble(
        m_lastUsedDeviceHandle.m_inputDeviceId);
    m_lastUsedDeviceHandle = handle;
    m_inputDriversList[static_cast<unsigned short>(m_lastUsedDeviceHandle.m_driverIndex)]->SwitchOnRumble(
        m_lastUsedDeviceHandle.m_inputDeviceId);
}

// 18009DEC0  hidinputmanager.cpp:877
void InputManager::SetDeadzone(float* deadzones, long count, CInputDeviceHandle handle) {
    if (InputDriver* driver = GetInputDriver(handle))
        driver->SetDeadzone(deadzones, count);
}

// 1800A1F90
void InputManager::AcquireDevices(void* window) {
    for (InputDriver* driver : *this)
        driver->AcquireDevices(window);
}

// 1800A1FF0  True when this was the first of the nested calls.
bool InputManager::AcquireMouse() {
    if (++m_MouseAcquireCount != 1)
        return false;
    for (InputDriver* driver : *this)
        driver->AcquireMouse();
    return true;
}

// 1800A2050  True when no call of AcquireMouse is left.
bool InputManager::UnacquireMouse() {
    if (m_MouseAcquireCount > 0)
        --m_MouseAcquireCount;
    if (m_MouseAcquireCount)
        return false;
    for (InputDriver* driver : *this)
        driver->UnacquireMouse();
    return true;
}

// 1800A23B0
bool InputManager::HasThereBeenAnyKeyInput() {
    for (InputDriver* driver : *this) {
        if (driver->HasThereBeenAnyKeyInput())
            return true;
    }
    return false;
}

// 180096A70  hidinputmanager.cpp:1013  From WM_CHAR. When the buffer is full the oldest character goes, even if this one
// is then ignored.
void InputManager::AddKeyboardCharacter(WCHAR character) {
    if (m_KeyboardCharacterCount >= KEYBOARD_CHARACTERS_MAX_COUNT) {
        memcpy(m_KeyboardCharacter, m_KeyboardCharacter + 1, sizeof(m_KeyboardCharacter) - sizeof(WCHAR));
        --m_KeyboardCharacterCount;
    }
    if (character >= ' ' || character == '\b' || character == '\r' || character == '\n' || character == '\t')
        m_KeyboardCharacter[m_KeyboardCharacterCount++] = character == '\n' ? '\r' : character;
}

// 180096D70  hidinputmanager.cpp:1041  What was typed since the last call.
const WCHAR* InputManager::GetKeyboardCharacters() {
    memcpy(Characters, m_KeyboardCharacter, m_KeyboardCharacterCount * sizeof(WCHAR));
    Characters[m_KeyboardCharacterCount] = 0;
    m_KeyboardCharacterCount = 0;
    return Characters;
}

// 180096A60  code/sound/soundcallbacks.h:112 by folding
const CInputDeviceHandle& InputManager::GetLastUsedDeviceHandle() const { return m_lastUsedDeviceHandle; }
}  // namespace HID
