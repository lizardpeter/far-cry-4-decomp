// HID::XInputDriver: the pads that XInput knows, shown as one device, the one used last. Its id is 1; no method looks
// at the id that it is given.
#pragma once
#include "code/engineservices/input/hid/hidrumble.h"
#include "external/microsoft/xinput.h"

namespace HID {
class XInputDriver : public InputDriver {
public:
    // Input indices.
    enum Input {
        DPAD_UP,
        LEFT_SHOULDER = 8,
        BUTTON_A = 10,
        BUTTON_B,
        BUTTON_COUNT = 14,
        LEFT_TRIGGER = 14,
        RIGHT_TRIGGER,
        LEFT_STICK_X,
        LEFT_STICK_Y,
        RIGHT_STICK_X,
        RIGHT_STICK_Y,
        INPUT_COUNT,
    };

    XInputDriver();
    ~XInputDriver() override;
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void Update(float deltaTime, EventHandler* eventHandler) override;
    unsigned short GetDeviceCount() const override;
    void GetAllDeviceIds(ndVector<uint32>& deviceIds) const override;
    DeviceType GetDeviceType(uint32 deviceId) const override;
    DeviceSubType GetDeviceSubType(uint32 deviceId) const override;
    DeviceSpecificType GetDeviceSpecificType(uint32 deviceId) const override;
    const GUID& GetDeviceGUID(uint32 deviceId) const override;
    const GUID& GetDeviceProductGUID(uint32 deviceId) const override;
    const WCHAR* GetDeviceName(uint32 deviceId) const override;
    float GetDeviceIdleTime(uint32 deviceId) const override;
    uint64 GetDeviceUserProfileId(uint32 deviceId) const override;
    unsigned char GetInputCount(uint32 deviceId) override;
    InputType GetInputType(uint32 deviceId, unsigned char inputIndex) override;
    float GetInputValue(uint32 deviceId, unsigned char inputIndex) override;
    const WCHAR* GetInputName(uint32 deviceId, unsigned char inputIndex) override;
    long GetInputIndex(uint32 deviceId, SpecificInput specificInput) override;
    bool IsButtonDown(uint32 deviceId, unsigned char inputIndex, TestMode testMode, FrameIndex frame) override;
    bool IsSignalTriggered(uint32 deviceId, unsigned char inputIndex, TestMode testMode) const override;
    bool IsGameController(uint32 deviceId) const override;
    void ClearDeviceInput(uint32 deviceId) override;
    void SetDeadzone(float* deadzones, long count) override;
    void StartRumble(uint32 deviceId, unsigned char channel, const CSmartPtr<IRumbleController>& controller,
                     float duration, float fadeIn, float fadeOut) override;
    void StopRumble(uint32 deviceId, unsigned char channel, float fadeOut) override;
    void PauseRumble(uint32 deviceId) override;
    void ResumeRumble(uint32 deviceId) override;
    void UpdateRumble() override;
    void SwitchOffRumble(uint32 deviceId) override;
    void SwitchOnRumble(uint32 deviceId) override;
    bool HasThereBeenAnyKeyInput() override;
    long GetLowLevelInputIndex(uint32 deviceId, unsigned char inputIndex) override;

private:
    enum { MAX_DEVICES = 4 };
    struct CXInputDeviceInfo {
        uint32 m_inputDeviceId;
        GUID m_GUID;
        _XINPUT_STATE m_State[2];
        _XINPUT_CAPABILITIES m_Capabilities;
        float m_IdleTime;
        uint32 m_CurrentStateIndex;
        bool m_IsConnected;
        bool m_IsRumbleOn;  // our name
    };
    FC4_SIZE(CXInputDeviceInfo, 0x54);

    float GetInputValue(uint32 deviceId, unsigned char inputIndex, FrameIndex frame);
    void UpdateRumbleInternal();
    static bool IsDeviceIdle(const _XINPUT_STATE& state);
    static uint32 GetButtonMask(unsigned short button);

    // The pad in use, or null when it isn't connected.
    __forceinline CXInputDeviceInfo* GetInputDeviceInfo() const {
        unsigned short index = static_cast<unsigned short>(m_currentDevice);
        if (index >= MAX_DEVICES || !m_Device[index].m_IsConnected)
            return nullptr;
        return const_cast<CXInputDeviceInfo*>(&m_Device[index]);
    }

    FC4_EXTERN_MEMBER long m_deadzone[INPUT_COUNT];  // set, but no code of the PC build reads it

    CRumble m_Rumble;
    CXInputDeviceInfo m_Device[MAX_DEVICES];
    uint32 unk_1f0;
    uint32 m_currentDevice;  // our name
};
FC4_SIZE(XInputDriver, 0x1f8);
}  // namespace HID
