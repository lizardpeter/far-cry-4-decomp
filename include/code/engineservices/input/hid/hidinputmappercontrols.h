// HID::Controls: what a control is made of (partial: Control, which stands for another named control, is not here).
#pragma once
#include "code/engineservices/input/hid/hidinputmanager.h"

namespace HID {
namespace Controls {
// One physical input of a control's definition, for the key binding screen.
class InputInfo {
public:
    enum Range { R_ALL_VALUES, R_POSITIVE_VALUES, R_NEGATIVE_VALUES };

    __forceinline InputInfo()
        : m_InputIndex(INVALID_INPUT_INDEX), m_LowLevelInputIndex(INVALID_INPUT_INDEX), m_InputType(INPUT_TYPE_INVALID),
          m_DeviceType(DEVICE_TYPE_INVALID), m_DeviceSubType(DEVICE_SUB_TYPE_INVALID),
          m_DeviceSpecificType(DEVICE_SPECIFIC_TYPE_INVALID), m_InputRange(R_ALL_VALUES), m_Flags(0) {
        m_DeviceName[0] = 0;
        m_InputName[0] = 0;
    }
    void SetDeviceInfo(DeviceType type, DeviceSubType subType, DeviceSpecificType specificType, const WCHAR* name);
    void SetInputInfo(InputType type, long index, long lowLevelIndex, const WCHAR* name, Range range);

private:
    WCHAR m_DeviceName[64];
    WCHAR m_InputName[64];
    long m_InputIndex;
    long m_LowLevelInputIndex;
    InputType m_InputType;
    DeviceType m_DeviceType;
    DeviceSubType m_DeviceSubType;
    DeviceSpecificType m_DeviceSpecificType;
    Range m_InputRange;
    unsigned char m_Flags;
};
FC4_SIZE(InputInfo, 0x120);

// A device a control reads from. It is given a GUID or nothing, and binds to the first device that fits.
class Device {
public:
    __forceinline Device() { memset(&m_DeviceGUID, 0, sizeof(m_DeviceGUID)); }
    virtual ~Device();
    virtual Device* Clone() const;
    virtual void ToString(char* out) const;
    virtual bool GetDeviceInfo(InputInfo& info) const;
    virtual bool OnDeviceConnected(const DeviceEvent& event);
    virtual void OnDeviceDisconnected(const DeviceEvent& event);
    virtual float GetIdleTime();
    virtual long GetInputIndex(SpecificInput specificInput);
    virtual long GetLowLevelInputIndex(unsigned char inputIndex);
    virtual InputType GetInputType(unsigned char inputIndex);
    virtual const WCHAR* GetInputName(unsigned char inputIndex);
    virtual float GetInputValue(unsigned char inputIndex);
    virtual bool IsInputDown(unsigned char inputIndex);
    virtual bool IsInputPressed(unsigned char inputIndex);
    virtual bool IsInputReleased(unsigned char inputIndex);
    virtual bool IsSignalTriggered(unsigned char) const { return false; }
    virtual CInputDeviceHandle GetDeviceHandle() const { return m_DeviceHandle; }
    virtual void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                             float fadeIn, float fadeOut);
    virtual void StopRumble(unsigned char channel, float fadeOut);

    static void* operator new(uint64 size) noexcept {
        return Client->Alloc(size, "HID::Controls::Device::operator new", nullptr);
    }
    static void operator delete(void* address) { Client->Free(address); }

protected:
    __forceinline bool IsBound() const { return m_Connected && m_DeviceHandle.IsValid(); }  // our name

    GUID m_DeviceGUID;
    CInputDeviceHandle m_DeviceHandle;
    bool m_Connected;  // not set by the constructor
};
FC4_SIZE(Device, 0x28);

class Mouse : public Device {
public:
    Device* Clone() const override;
    bool OnDeviceConnected(const DeviceEvent& event) override;
};

class Keyboard : public Device {
public:
    Device* Clone() const override;
    bool OnDeviceConnected(const DeviceEvent& event) override;
};

class AbstractInput {
public:
    enum DefinitionFlags {
        DF_NONE = 0,
        DF_POSITIVE_VALUES = 1,
        DF_NEGATIVE_VALUES = 2,
        DF_INVERTED = 4,
        DF_INCLUDE_MODIFIERS = 8,
        DF_INCLUDE_SECONDARY_INPUTS = 0x10,
    };

    __forceinline AbstractInput() {}
    virtual ~AbstractInput() {;}  // not {}: clang would leave out the vtable store of the original
    virtual AbstractInput* Clone() const = 0;
    virtual void ToString(char* out) const = 0;
    virtual void GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const = 0;
    virtual bool NeedsUpdate() = 0;
    virtual void Update(float deltaTime) = 0;
    virtual void OnDeviceConnected(const DeviceEvent& event) = 0;
    virtual void OnDeviceDisconnected(const DeviceEvent& event) = 0;
    virtual float GetControlIdleTime() = 0;
    virtual float GetControlValue() = 0;
    virtual bool IsControlDown() = 0;
    virtual bool IsControlPressed() = 0;
    virtual bool IsControlReleased() = 0;
    virtual bool IsSignalTriggered() const = 0;
    virtual void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                             float fadeIn, float fadeOut) = 0;
    virtual void StopRumble(unsigned char channel, float fadeOut) = 0;
    virtual CInputDeviceHandle GetDeviceHandle() const = 0;

    static void* operator new(uint64 size) noexcept {
        return Client->Alloc(size, "HID::Controls::DeviceInput::operator new", nullptr);
    }
    static void operator delete(void* address) { Client->Free(address); }
};

class NullInput : public AbstractInput {
public:
    NullInput();
    ~NullInput() override;
    AbstractInput* Clone() const override;
    void ToString(char* out) const override;
    void GetControlDefinition(Array<InputInfo>&, DefinitionFlags) const override {}
    bool NeedsUpdate() override { return false; }
    void Update(float) override {}
    void OnDeviceConnected(const DeviceEvent&) override {}
    void OnDeviceDisconnected(const DeviceEvent&) override {}
    float GetControlIdleTime() override { return -1.0f; }
    float GetControlValue() override { return 0.0f; }
    bool IsControlDown() override { return false; }
    bool IsControlPressed() override { return false; }
    bool IsControlReleased() override { return false; }
    bool IsSignalTriggered() const override { return false; }
    void StartRumble(unsigned char, const CSmartPtr<IRumbleController>&, float, float, float) override {}
    void StopRumble(unsigned char, float) override {}
    CInputDeviceHandle GetDeviceHandle() const override { return CInputDeviceHandle(); }
};

// One input of a device.
class Input : public AbstractInput {
public:
    Input(const Device& device, unsigned char inputIndex);
    ~Input() override;
    AbstractInput* Clone() const override;
    void ToString(char* out) const override;
    void GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const override;
    bool NeedsUpdate() override { return false; }
    void Update(float) override {}
    void OnDeviceConnected(const DeviceEvent& event) override;
    void OnDeviceDisconnected(const DeviceEvent& event) override;
    float GetControlIdleTime() override;
    float GetControlValue() override;
    bool IsControlDown() override;
    bool IsControlPressed() override;
    bool IsControlReleased() override;
    bool IsSignalTriggered() const override;
    void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                     float fadeIn, float fadeOut) override;
    void StopRumble(unsigned char channel, float fadeOut) override;
    CInputDeviceHandle GetDeviceHandle() const override;

private:
    __forceinline Input(const Input* input)
        : m_Device(input->m_Device->Clone()), m_InputIndex(input->m_InputIndex),
          m_SepcificInputIndex(input->m_SepcificInputIndex) {}

    Device* m_Device;
    unsigned char m_InputIndex;
    SpecificInput m_SepcificInputIndex;  // the original's spelling. Looked up again on each device, if it isn't 0
};
FC4_SIZE(Input, 0x18);

// Either of two controls.
class Or : public AbstractInput {
public:
    Or(const AbstractInput& left, const AbstractInput& right);
    ~Or() override;
    AbstractInput* Clone() const override;
    void ToString(char* out) const override;
    void GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const override;
    bool NeedsUpdate() override;
    void Update(float deltaTime) override;
    void OnDeviceConnected(const DeviceEvent& event) override;
    void OnDeviceDisconnected(const DeviceEvent& event) override;
    float GetControlIdleTime() override;
    float GetControlValue() override;
    bool IsControlDown() override;
    bool IsControlPressed() override;
    bool IsControlReleased() override;
    bool IsSignalTriggered() const override { return false; }
    void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                     float fadeIn, float fadeOut) override;
    void StopRumble(unsigned char channel, float fadeOut) override;
    CInputDeviceHandle GetDeviceHandle() const override { return CInputDeviceHandle(); }

private:
    __forceinline Or(const AbstractInput* left, const AbstractInput* right)
        : m_LeftInput(left->Clone()), m_RightInput(right->Clone()) {}

    AbstractInput* m_LeftInput;
    AbstractInput* m_RightInput;
};
FC4_SIZE(Or, 0x18);

// Two controls together. Its methods that work like Or's share their code with them in the original.
class And : public AbstractInput {
public:
    And(const AbstractInput& left, const AbstractInput& right);
    ~And() override;
    AbstractInput* Clone() const override;
    void ToString(char* out) const override;
    void GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const override;
    bool NeedsUpdate() override;
    void Update(float deltaTime) override;
    void OnDeviceConnected(const DeviceEvent& event) override;
    void OnDeviceDisconnected(const DeviceEvent& event) override;
    float GetControlIdleTime() override;
    float GetControlValue() override;
    bool IsControlDown() override;
    bool IsControlPressed() override;
    bool IsControlReleased() override;
    bool IsSignalTriggered() const override { return false; }
    void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                     float fadeIn, float fadeOut) override;
    void StopRumble(unsigned char channel, float fadeOut) override;
    CInputDeviceHandle GetDeviceHandle() const override { return CInputDeviceHandle(); }

private:
    __forceinline And(const AbstractInput* left, const AbstractInput* right)
        : m_LeftInput(left->Clone()), m_RightInput(right->Clone()) {}

    AbstractInput* m_LeftInput;
    AbstractInput* m_RightInput;
};
FC4_SIZE(And, 0x18);

// A control with its value negated (`invert="1"`).
class Neg : public AbstractInput {
public:
    Neg(const AbstractInput& input);
    ~Neg() override;
    AbstractInput* Clone() const override;
    void ToString(char* out) const override;
    void GetControlDefinition(Array<InputInfo>& infos, DefinitionFlags flags) const override;
    bool NeedsUpdate() override;
    void Update(float deltaTime) override;
    void OnDeviceConnected(const DeviceEvent& event) override;
    void OnDeviceDisconnected(const DeviceEvent& event) override;
    float GetControlIdleTime() override;
    float GetControlValue() override;
    bool IsControlDown() override;
    bool IsControlPressed() override;
    bool IsControlReleased() override;
    bool IsSignalTriggered() const override { return false; }
    void StartRumble(unsigned char channel, const CSmartPtr<IRumbleController>& controller, float duration,
                     float fadeIn, float fadeOut) override;
    void StopRumble(unsigned char channel, float fadeOut) override;
    CInputDeviceHandle GetDeviceHandle() const override;

private:
    __forceinline Neg(const AbstractInput* input) : m_Input(input->Clone()) {}

    AbstractInput* m_Input;
};
FC4_SIZE(Neg, 0x10);
}  // namespace Controls
}  // namespace HID
