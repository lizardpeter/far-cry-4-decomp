// code/engineservices/input/hid/hidinputmappercontrols.cpp (partial). Not here yet: Control, which stands
// for another named control.
#include "code/engineservices/input/hid/hidinputmappercontrols.h"

namespace HID {
namespace Controls {
// Our name for what both SetInfo methods end with. Null leaves the name as it was.
template <uint64 N> __forceinline void CopyName(WCHAR (&to)[N], const WCHAR* from) {
    if (!from)
        return;
    WCHAR* p = to;
    for (uint64 n = 1; *from && n < N; ++n)
        *p++ = *from++;
    *p = 0;
}

// hidinputmappercontrols.cpp:124 and the one before it; both expanded in place on PC.
__forceinline void InputInfo::SetDeviceInfo(DeviceType type, DeviceSubType subType, DeviceSpecificType specificType,
                                            const WCHAR* name) {
    m_DeviceType = type;
    m_DeviceSubType = subType;
    m_DeviceSpecificType = specificType;
    CopyName(m_DeviceName, name);
}
__forceinline void InputInfo::SetInputInfo(InputType type, long index, long lowLevelIndex, const WCHAR* name,
                                           Range range) {
    m_InputType = type;
    m_InputIndex = index;
    m_LowLevelInputIndex = lowLevelIndex;
    m_InputRange = range;
    CopyName(m_InputName, name);
}

// 180096E00  hidinputmappercontrols.cpp:274
Device::~Device() {;}  // not {}: clang would leave out the vtable store of the original

// 180099730  hidinputmappercontrols.cpp:283
Device* Device::Clone() const {
    Device* device = new Device;
    if (device) {
        device->m_DeviceGUID = m_DeviceGUID;
        device->m_DeviceHandle = m_DeviceHandle;
        device->m_Connected = m_Connected;
    }
    return device;
}

// 180096E10  hidinputmappercontrols.cpp:301, shared by all ToString methods: names are left out of this build
void Device::ToString(char* out) const { *out = 0; }

// 18009E320  hidinputmappercontrols.cpp:327
bool Device::GetDeviceInfo(InputInfo& info) const {
    if (!m_Connected)
        return false;
    InputManager* manager = InputManager::Get();
    const WCHAR* name = manager->GetDeviceName(m_DeviceHandle);
    InputDriver* driver = manager->GetInputDriver(m_DeviceHandle);
    DeviceSpecificType specificType =
        driver ? driver->GetDeviceSpecificType(m_DeviceHandle.m_inputDeviceId) : DEVICE_SPECIFIC_TYPE_INVALID;
    driver = manager->GetInputDriver(m_DeviceHandle);
    DeviceSubType subType = driver ? driver->GetDeviceSubType(m_DeviceHandle.m_inputDeviceId) : DEVICE_SUB_TYPE_INVALID;
    driver = manager->GetInputDriver(m_DeviceHandle);
    DeviceType type = driver ? driver->GetDeviceType(m_DeviceHandle.m_inputDeviceId) : DEVICE_TYPE_INVALID;
    info.SetDeviceInfo(type, subType, specificType, name);
    return true;
}

// 18009E470  hidinputmappercontrols.cpp:351
bool Device::OnDeviceConnected(const DeviceEvent& event) {
    if (m_DeviceHandle.IsValid()) {
        if (m_DeviceHandle != event.m_DeviceHandle)
            return false;
    } else {
        if (!InputManager::Get()->GetDeviceGUID(event.m_DeviceHandle).IsEqual(m_DeviceGUID))
            return false;
        m_DeviceHandle = event.m_DeviceHandle;
    }
    m_Connected = true;
    return true;
}

// 1800997C0  hidinputmappercontrols.cpp:376
void Device::OnDeviceDisconnected(const DeviceEvent& event) {
    if (IsBound() && !(m_DeviceHandle != event.m_DeviceHandle))
        m_Connected = false;
}

// 18009E530  hidinputmappercontrols.cpp:391
InputType Device::GetInputType(unsigned char inputIndex) {
    return IsBound() ? InputManager::Get()->GetInputType(m_DeviceHandle, inputIndex) : INPUT_TYPE_INVALID;
}

// 18009E570  hidinputmappercontrols.cpp:404
long Device::GetLowLevelInputIndex(unsigned char inputIndex) {
    return IsBound() ? InputManager::Get()->GetLowLevelInputIndex(m_DeviceHandle, inputIndex) : 0;
}

// 18009E5C0  hidinputmappercontrols.cpp:417
const WCHAR* Device::GetInputName(unsigned char inputIndex) {
    return IsBound() ? InputManager::Get()->GetInputName(m_DeviceHandle, inputIndex) : nullptr;
}

// 18009E610  hidinputmappercontrols.cpp:430  Of the device used last, whichever this one is.
float Device::GetIdleTime() {
    if (!m_Connected)
        return -1.0f;
    InputManager* manager = InputManager::Get();
    InputDriver* driver = manager->GetInputDriver(manager->m_lastUsedDeviceHandle);
    return driver ? driver->GetDeviceIdleTime(manager->m_lastUsedDeviceHandle.m_inputDeviceId) : -1.0f;
}

// 18009E650  hidinputmappercontrols.cpp:443
long Device::GetInputIndex(SpecificInput specificInput) {
    return IsBound() ? InputManager::Get()->GetInputIndex(m_DeviceHandle, specificInput) : -1;
}

// 18009E6A0  hidinputmappercontrols.cpp:456
float Device::GetInputValue(unsigned char inputIndex) {
    return IsBound() ? InputManager::Get()->GetInputValue(m_DeviceHandle, inputIndex) : 0.0f;
}

// 18009E6F0  hidinputmappercontrols.cpp:469
bool Device::IsInputDown(unsigned char inputIndex) {
    return IsBound() && InputManager::Get()->IsButtonDown(m_DeviceHandle, inputIndex, InputDriver::TM_ABSOLUTE);
}

// 18009E740  hidinputmappercontrols.cpp:482
bool Device::IsInputPressed(unsigned char inputIndex) {
    return IsBound() && InputManager::Get()->IsButtonPressed(m_DeviceHandle, inputIndex, InputDriver::TM_ABSOLUTE);
}

// 18009E790  hidinputmappercontrols.cpp:495
bool Device::IsInputReleased(unsigned char inputIndex) {
    return IsBound() && InputManager::Get()->IsButtonReleased(m_DeviceHandle, inputIndex, InputDriver::TM_ABSOLUTE);
}

// 18009E7E0  hidinputmappercontrols.cpp:518
void Device::StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                         float fadeIn, float fadeOut) {
    if (!IsBound())
        return;
    if (InputDriver* driver = InputManager::Get()->GetInputDriver(m_DeviceHandle))
        driver->StartRumble(m_DeviceHandle.m_inputDeviceId, channel, controller, duration, fadeIn, fadeOut);
}

// 1800A2710  hidinputmappercontrols.cpp:531
void Device::StopRumble(unsigned char channel, float fadeOut) {
    if (IsBound())
        InputManager::Get()->StopRumble(m_DeviceHandle, channel, fadeOut);
}

// 18009E850  hidinputmappercontrols.cpp:547  Unbound, with m_Connected left as the memory was.
Device* Mouse::Clone() const { return new Mouse; }

// 18009E8A0  hidinputmappercontrols.cpp:576  The first mouse, for good.
bool Mouse::OnDeviceConnected(const DeviceEvent& event) {
    if (m_DeviceHandle.IsValid()) {
        if (m_DeviceHandle != event.m_DeviceHandle)
            return false;
    } else {
        InputDriver* driver = InputManager::Get()->GetInputDriver(event.m_DeviceHandle);
        if (!driver || driver->GetDeviceType(event.m_DeviceHandle.m_inputDeviceId) != DEVICE_TYPE_MOUSE)
            return false;
        m_DeviceHandle = event.m_DeviceHandle;
    }
    m_Connected = true;
    return true;
}

// 18009E940  hidinputmappercontrols.cpp:662
Device* Keyboard::Clone() const { return new Keyboard; }

// 18009E990  hidinputmappercontrols.cpp:690  The newest keyboard, unlike the mouse.
bool Keyboard::OnDeviceConnected(const DeviceEvent& event) {
    bool connected = m_DeviceHandle.IsValid() && !(m_DeviceHandle != event.m_DeviceHandle);
    InputDriver* driver = InputManager::Get()->GetInputDriver(event.m_DeviceHandle);
    if (driver && driver->GetDeviceType(event.m_DeviceHandle.m_inputDeviceId) == DEVICE_TYPE_KEYBOARD) {
        m_DeviceHandle = event.m_DeviceHandle;
        connected = true;
    }
    if (connected)
        m_Connected = true;
    return connected;
}

// 180099830  hidinputmappercontrols.cpp:1210
NullInput::NullInput() {}

// 180096E20  hidinputmappercontrols.cpp:1218, shared with ~AbstractInput
NullInput::~NullInput() {;}

// 180099840  hidinputmappercontrols.cpp:1226
AbstractInput* NullInput::Clone() const { return new NullInput; }

void NullInput::ToString(char* out) const { *out = 0; }

// 180096E30  hidinputmappercontrols.cpp:1353
Input::Input(const Device& device, unsigned char inputIndex)
    : m_Device(device.Clone()), m_InputIndex(inputIndex), m_SepcificInputIndex(SPECIFIC_INPUT_INVALID) {}

// 180096E90  hidinputmappercontrols.cpp:1384
Input::~Input() {
    if (m_Device) {
        delete m_Device;
        m_Device = nullptr;
    }
}

// 180096ED0  hidinputmappercontrols.cpp:1397
AbstractInput* Input::Clone() const { return new Input(this); }

void Input::ToString(char* out) const { *out = 0; }

// 1800AC170  hidinputmappercontrols.cpp:1464
void Input::GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const {
    InputInfo info;
    if (m_InputIndex == INVALID_INPUT_INDEX || !m_Device || !m_Device->GetDeviceInfo(info))
        return;
    InputInfo::Range range = InputInfo::R_ALL_VALUES;
    switch (flags & (DF_POSITIVE_VALUES | DF_NEGATIVE_VALUES)) {
    case DF_POSITIVE_VALUES:
        range = InputInfo::R_POSITIVE_VALUES;
        break;
    case DF_NEGATIVE_VALUES:
        range = InputInfo::R_NEGATIVE_VALUES;
        break;
    }
    const WCHAR* name = m_Device->GetInputName(m_InputIndex);
    long lowLevelIndex = m_Device->GetLowLevelInputIndex(m_InputIndex);
    info.SetInputInfo(m_Device->GetInputType(m_InputIndex), m_InputIndex, lowLevelIndex, name, range);
    infos.PushBack(info);
}

// 180096F40  hidinputmappercontrols.cpp:1510
void Input::OnDeviceConnected(const DeviceEvent& event) {
    if (!m_Device || !m_Device->OnDeviceConnected(event) || m_SepcificInputIndex == SPECIFIC_INPUT_INVALID)
        return;
    long inputIndex = m_Device->GetInputIndex(m_SepcificInputIndex);
    if (inputIndex != -1)
        m_InputIndex = static_cast<unsigned char>(inputIndex);
}

// 180821E50  hidinputmappercontrols.cpp:1530
void Input::OnDeviceDisconnected(const DeviceEvent& event) {
    if (m_Device)
        m_Device->OnDeviceDisconnected(event);
}

// 180096F80  hidinputmappercontrols.cpp:1542
float Input::GetControlIdleTime() { return m_Device ? m_Device->GetIdleTime() : -1.0f; }

// 180096FA0  hidinputmappercontrols.cpp:1557
float Input::GetControlValue() { return m_Device ? m_Device->GetInputValue(m_InputIndex) : 0.0f; }

// 180096FC0  hidinputmappercontrols.cpp:1572
bool Input::IsControlDown() { return m_Device && m_Device->IsInputDown(m_InputIndex); }

// 180096FE0  hidinputmappercontrols.cpp:1587
bool Input::IsControlPressed() { return m_Device && m_Device->IsInputPressed(m_InputIndex); }

// 180097000  hidinputmappercontrols.cpp:1602
bool Input::IsControlReleased() { return m_Device && m_Device->IsInputReleased(m_InputIndex); }

// 180097020  hidinputmappercontrols.cpp:1618
bool Input::IsSignalTriggered() const { return m_Device && m_Device->IsSignalTriggered(m_InputIndex); }

// 180097040  hidinputmappercontrols.cpp:1641
void Input::StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                        float fadeIn, float fadeOut) {
    if (m_Device)
        m_Device->StartRumble(channel, controller, duration, fadeIn, fadeOut);
}

// 180821EF0  hidinputmappercontrols.cpp:1655
void Input::StopRumble(unsigned char channel, float fadeOut) {
    if (m_Device)
        m_Device->StopRumble(channel, fadeOut);
}

// 180096E70
CInputDeviceHandle Input::GetDeviceHandle() const { return m_Device->GetDeviceHandle(); }

// 1800970F0  hidinputmappercontrols.cpp:2512
Or::Or(const AbstractInput& left, const AbstractInput& right)
    : m_LeftInput(left.Clone()), m_RightInput(right.Clone()) {}

// 180097140  hidinputmappercontrols.cpp:2525
Or::~Or() {
    delete m_LeftInput;
    m_LeftInput = nullptr;
    delete m_RightInput;
    m_RightInput = nullptr;
}

// 1800971A0  hidinputmappercontrols.cpp:2538
AbstractInput* Or::Clone() const { return new Or(m_LeftInput, m_RightInput); }

void Or::ToString(char* out) const { *out = 0; }

// 1800976D0  hidinputmappercontrols.cpp:2580, shared with And's
void Or::GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const {
    if (m_LeftInput)
        m_LeftInput->GetControlDefinition(infos, flags);
    if (m_RightInput)
        m_RightInput->GetControlDefinition(infos, flags);
}

// 180097720  hidinputmappercontrols.cpp:2597, shared with And's
void Or::OnDeviceConnected(const DeviceEvent& event) {
    if (m_LeftInput)
        m_LeftInput->OnDeviceConnected(event);
    if (m_RightInput)
        m_RightInput->OnDeviceConnected(event);
}

// 180097220  hidinputmappercontrols.cpp:2614, shared with And's
void Or::OnDeviceDisconnected(const DeviceEvent& event) {
    if (m_LeftInput)
        m_LeftInput->OnDeviceDisconnected(event);
    if (m_RightInput)
        m_RightInput->OnDeviceDisconnected(event);
}

// 18009ECC0  hidinputmappercontrols.cpp:2631, shared with And's  The shorter of the two that there are.
float Or::GetControlIdleTime() {
    float idleTime = -1.0f;
    if (m_LeftInput)
        idleTime = m_LeftInput->GetControlIdleTime();
    if (m_RightInput) {
        float right = m_RightInput->GetControlIdleTime();
        if (right >= 0.0f && (idleTime < 0.0f || right <= idleTime))
            idleTime = right;
    }
    return idleTime;
}

// 180097440  hidinputmappercontrols.cpp:2752, shared with And's
bool Or::NeedsUpdate() {
    bool needsUpdate = false;
    if (m_LeftInput)
        needsUpdate |= m_LeftInput->NeedsUpdate();
    if (m_RightInput)
        needsUpdate |= m_RightInput->NeedsUpdate();
    return needsUpdate;
}

// 1800974A0  hidinputmappercontrols.cpp:2772, shared with And's
void Or::Update(float deltaTime) {
    if (m_LeftInput)
        m_LeftInput->Update(deltaTime);
    if (m_RightInput)
        m_RightInput->Update(deltaTime);
}

// 1800974F0  hidinputmappercontrols.cpp:2790, shared with And's
void Or::StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                     float fadeIn, float fadeOut) {
    if (m_LeftInput)
        m_LeftInput->StartRumble(channel, controller, duration, fadeIn, fadeOut);
    if (m_RightInput)
        m_RightInput->StartRumble(channel, controller, duration, fadeIn, fadeOut);
}

// 180097930  hidinputmappercontrols.cpp:2807, shared with And's
void Or::StopRumble(unsigned char channel, float fadeOut) {
    if (m_LeftInput)
        m_LeftInput->StopRumble(channel, fadeOut);
    if (m_RightInput)
        m_RightInput->StopRumble(channel, fadeOut);
}

// 18009ED20  hidinputmappercontrols.cpp:2670  The one that is further from 0, or the sum when they point apart.
float Or::GetControlValue() {
    float left = m_LeftInput ? m_LeftInput->GetControlValue() : 0.0f;
    float right = m_RightInput ? m_RightInput->GetControlValue() : 0.0f;
    if (left >= 0.0f && right >= 0.0f)
        return left > right ? left : right;
    if (left < 0.0f && right < 0.0f)
        return left < right ? left : right;
    return right + left;
}

// 180097260  hidinputmappercontrols.cpp:2706
bool Or::IsControlDown() {
    if (!m_LeftInput || !m_RightInput)
        return false;
    bool right = m_RightInput->IsControlDown();
    bool left = m_LeftInput->IsControlDown();
    return left || right;
}

// 1800972D0  hidinputmappercontrols.cpp:2721  Not when the other one is held already.
bool Or::IsControlPressed() {
    if (!m_LeftInput || !m_RightInput)
        return false;
    bool rightPressed = m_RightInput->IsControlPressed();
    bool leftPressed = m_LeftInput->IsControlPressed();
    bool rightDown = m_RightInput->IsControlDown();
    bool leftDown = m_LeftInput->IsControlDown();
    return (leftPressed && !rightDown) || (rightPressed && !leftDown) || (leftPressed && rightPressed);
}

// 180097390  hidinputmappercontrols.cpp:2736
bool Or::IsControlReleased() {
    if (!m_LeftInput || !m_RightInput)
        return false;
    bool rightReleased = m_RightInput->IsControlReleased();
    bool leftReleased = m_LeftInput->IsControlReleased();
    bool rightDown = m_RightInput->IsControlDown();
    bool leftDown = m_LeftInput->IsControlDown();
    return (leftReleased || rightReleased) && !leftDown && !rightDown;
}

// 1800975A0  hidinputmappercontrols.cpp:2829
And::And(const AbstractInput& left, const AbstractInput& right)
    : m_LeftInput(left.Clone()), m_RightInput(right.Clone()) {}

// 1800975F0  hidinputmappercontrols.cpp:2842
And::~And() {
    delete m_LeftInput;
    m_LeftInput = nullptr;
    delete m_RightInput;
    m_RightInput = nullptr;
}

// 180097650  hidinputmappercontrols.cpp:2855
AbstractInput* And::Clone() const { return new And(m_LeftInput, m_RightInput); }

void And::ToString(char* out) const { *out = 0; }

// 1800976D0  hidinputmappercontrols.cpp:2580
void And::GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const {
    if (m_LeftInput)
        m_LeftInput->GetControlDefinition(infos, flags);
    if (m_RightInput)
        m_RightInput->GetControlDefinition(infos, flags);
}

// 180097720  hidinputmappercontrols.cpp:2597
void And::OnDeviceConnected(const DeviceEvent& event) {
    if (m_LeftInput)
        m_LeftInput->OnDeviceConnected(event);
    if (m_RightInput)
        m_RightInput->OnDeviceConnected(event);
}

// 180097220  hidinputmappercontrols.cpp:2614
void And::OnDeviceDisconnected(const DeviceEvent& event) {
    if (m_LeftInput)
        m_LeftInput->OnDeviceDisconnected(event);
    if (m_RightInput)
        m_RightInput->OnDeviceDisconnected(event);
}

// 18009ECC0  hidinputmappercontrols.cpp:2631  The shorter of the two that there are.
float And::GetControlIdleTime() {
    float idleTime = -1.0f;
    if (m_LeftInput)
        idleTime = m_LeftInput->GetControlIdleTime();
    if (m_RightInput) {
        float right = m_RightInput->GetControlIdleTime();
        if (right >= 0.0f && (idleTime < 0.0f || right <= idleTime))
            idleTime = right;
    }
    return idleTime;
}

// 180097440  hidinputmappercontrols.cpp:2752
bool And::NeedsUpdate() {
    bool needsUpdate = false;
    if (m_LeftInput)
        needsUpdate |= m_LeftInput->NeedsUpdate();
    if (m_RightInput)
        needsUpdate |= m_RightInput->NeedsUpdate();
    return needsUpdate;
}

// 1800974A0  hidinputmappercontrols.cpp:2772
void And::Update(float deltaTime) {
    if (m_LeftInput)
        m_LeftInput->Update(deltaTime);
    if (m_RightInput)
        m_RightInput->Update(deltaTime);
}

// 1800974F0  hidinputmappercontrols.cpp:2790
void And::StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                      float fadeIn, float fadeOut) {
    if (m_LeftInput)
        m_LeftInput->StartRumble(channel, controller, duration, fadeIn, fadeOut);
    if (m_RightInput)
        m_RightInput->StartRumble(channel, controller, duration, fadeIn, fadeOut);
}

// 180097930  hidinputmappercontrols.cpp:2807
void And::StopRumble(unsigned char channel, float fadeOut) {
    if (m_LeftInput)
        m_LeftInput->StopRumble(channel, fadeOut);
    if (m_RightInput)
        m_RightInput->StopRumble(channel, fadeOut);
}

// 180097760  hidinputmappercontrols.cpp:2981
float And::GetControlValue() {
    float left = m_LeftInput ? m_LeftInput->GetControlValue() : 0.0f;
    float right = m_RightInput ? m_RightInput->GetControlValue() : 0.0f;
    return right * left;
}

// 1800977C0  hidinputmappercontrols.cpp:3017
bool And::IsControlDown() {
    return m_LeftInput && m_RightInput && m_LeftInput->IsControlDown() && m_RightInput->IsControlDown();
}

// 180097810  hidinputmappercontrols.cpp:3032
bool And::IsControlPressed() {
    if (!m_LeftInput || !m_RightInput)
        return false;
    return (m_LeftInput->IsControlPressed() || m_RightInput->IsControlPressed()) && m_LeftInput->IsControlDown() &&
           m_RightInput->IsControlDown();
}

// 180097880  hidinputmappercontrols.cpp:3047
bool And::IsControlReleased() {
    if (!m_LeftInput || !m_RightInput)
        return false;
    bool leftReleased = m_LeftInput->IsControlReleased();
    bool rightReleased = m_RightInput->IsControlReleased();
    bool leftDown = m_LeftInput->IsControlDown();
    bool rightDown = m_RightInput->IsControlDown();
    return (rightReleased && leftDown) || (leftReleased && (rightDown || rightReleased));
}

// 180097990  hidinputmappercontrols.cpp:3402
Neg::Neg(const AbstractInput& input) : m_Input(input.Clone()) {}

// 180097A10  hidinputmappercontrols.cpp:3414
Neg::~Neg() {
    delete m_Input;
    m_Input = nullptr;
}

// 180097A50  hidinputmappercontrols.cpp:3424
AbstractInput* Neg::Clone() const { return new Neg(m_Input); }

void Neg::ToString(char* out) const { *out = 0; }

// 180097AC0  hidinputmappercontrols.cpp:3462
void Neg::GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const {
    if (m_Input)
        m_Input->GetControlDefinition(infos, static_cast<DefinitionFlags>(flags ^ DF_INVERTED));
}

// 180591250  hidinputmappercontrols.cpp:3483
void Neg::OnDeviceConnected(const DeviceEvent& event) {
    if (m_Input)
        m_Input->OnDeviceConnected(event);
}

// 180821E70
void Neg::OnDeviceDisconnected(const DeviceEvent& event) {
    if (m_Input)
        m_Input->OnDeviceDisconnected(event);
}

// 180097B00  hidinputmappercontrols.cpp:3507
float Neg::GetControlIdleTime() { return m_Input ? m_Input->GetControlIdleTime() : -1.0f; }

// 180097B20  hidinputmappercontrols.cpp:3521
float Neg::GetControlValue() { return m_Input ? -m_Input->GetControlValue() : 0.0f; }

// 180097B50  hidinputmappercontrols.cpp:3536
bool Neg::IsControlDown() { return m_Input && m_Input->IsControlDown(); }

// 180097B70  hidinputmappercontrols.cpp:3551
bool Neg::IsControlPressed() { return m_Input && m_Input->IsControlPressed(); }

// 180097B90  hidinputmappercontrols.cpp:3566
bool Neg::IsControlReleased() { return m_Input && m_Input->IsControlReleased(); }

// 180097BB0
bool Neg::NeedsUpdate() { return m_Input && m_Input->NeedsUpdate(); }

// 180821E50
void Neg::Update(float deltaTime) {
    if (m_Input)
        m_Input->Update(deltaTime);
}

// 180097BD0  hidinputmappercontrols.cpp:3599
void Neg::StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                      float fadeIn, float fadeOut) {
    if (m_Input)
        m_Input->StartRumble(channel, controller, duration, fadeIn, fadeOut);
}

// 180097C10  hidinputmappercontrols.cpp:3611
void Neg::StopRumble(unsigned char channel, float fadeOut) {
    if (m_Input)
        m_Input->StopRumble(channel, fadeOut);
}

// 1800979C0
CInputDeviceHandle Neg::GetDeviceHandle() const { return m_Input ? m_Input->GetDeviceHandle() : CInputDeviceHandle(); }
}  // namespace Controls
}  // namespace HID
