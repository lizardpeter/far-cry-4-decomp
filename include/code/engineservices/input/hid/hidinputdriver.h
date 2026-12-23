// HID::InputDriver: one kind of input device (DirectInput, XInput, the PS4 pad on PC).
#pragma once
#include "code/core/containers/vector.h"
#include "code/engineservices/input/hid/hiddefinitions.h"
#include "code/engineservices/input/hid/hidguid.h"

template <class T> class CSmartPtr;

// code/core/basic/dynamictype.h (partial)
class CDynamicType {
public:
    struct SHierarchyInfo;

    virtual ~CDynamicType();
    virtual const SHierarchyInfo* GetHierarchyInfo() const;
};

namespace HID {
class InputDriver;
class IRumbleController;

class EventHandler {
public:
    virtual ~EventHandler();
    virtual void DeviceDisconnectedNotification(uint32 deviceId, InputDriver* driver) = 0;
    virtual void DeviceConnectedNotification(uint32 deviceId, InputDriver* driver) = 0;
};

// Device ids start at 1.
class InputDriver : public CDynamicType {
public:
    enum FrameIndex { FI_CURRENT_FRAME, FI_PREVIOUS_FRAME };
    enum TestMode { TM_ABSOLUTE, TM_NEGATIVE, TM_POSITIVE };

    virtual void Update(float deltaTime, EventHandler* eventHandler) = 0;
    virtual unsigned short GetDeviceCount() const = 0;
    virtual void GetAllDeviceIds(ndVector<uint32>& deviceIds) const = 0;
    virtual DeviceType GetDeviceType(uint32 deviceId) const = 0;
    virtual DeviceSubType GetDeviceSubType(uint32 deviceId) const = 0;
    virtual DeviceSpecificType GetDeviceSpecificType(uint32 deviceId) const = 0;
    virtual const GUID& GetDeviceGUID(uint32 deviceId) const = 0;
    virtual const GUID& GetDeviceProductGUID(uint32 deviceId) const = 0;
    virtual const WCHAR* GetDeviceName(uint32 deviceId) const = 0;
    virtual float GetDeviceIdleTime(uint32 deviceId) const = 0;
    virtual uint64 GetDeviceUserProfileId(uint32 deviceId) const = 0;
    virtual unsigned char GetInputCount(uint32 deviceId) = 0;
    virtual InputType GetInputType(uint32 deviceId, unsigned char inputIndex) = 0;
    virtual float GetInputValue(uint32 deviceId, unsigned char inputIndex) = 0;
    virtual const WCHAR* GetInputName(uint32 deviceId, unsigned char inputIndex) = 0;
    virtual long GetInputIndex(uint32 deviceId, SpecificInput specificInput) = 0;
    virtual bool IsButtonDown(uint32 deviceId, unsigned char inputIndex, TestMode testMode, FrameIndex frame) = 0;
    virtual bool IsSignalTriggered(uint32 deviceId, unsigned char inputIndex, TestMode testMode) const = 0;
    virtual bool IsGameController(uint32 deviceId) const = 0;
    virtual void ClearDeviceInput(uint32 deviceId) = 0;
    virtual void SetDeadzone(float* deadzones, long count) = 0;
    virtual void ScanDevices() = 0;
    virtual void AcquireDevices(void* window) = 0;
    virtual void AcquireMouse() = 0;
    virtual void UnacquireDevices() = 0;
    virtual void UnacquireMouse() = 0;
    virtual bool IsMouseCaptured() const = 0;
    virtual void SetMouseExclusive(bool exclusive, void* window) = 0;
    virtual void StartRumble(uint32 deviceId, unsigned char channel, const CSmartPtr<IRumbleController>& controller,
                             float duration, float fadeIn, float fadeOut) = 0;
    virtual void StopRumble(uint32 deviceId, unsigned char channel, float fadeOut) = 0;
    virtual void PauseRumble(uint32 deviceId) = 0;
    virtual void ResumeRumble(uint32 deviceId) = 0;
    virtual void UpdateRumble() = 0;
    virtual void SwitchOffRumble(uint32 deviceId) = 0;
    virtual void SwitchOnRumble(uint32 deviceId) = 0;
    virtual bool HasThereBeenAnyKeyInput() = 0;
    virtual long GetLowLevelInputIndex(uint32 deviceId, unsigned char inputIndex) = 0;

    // Maps what lies outside the dead zone onto [-1, 1]; 1 can be passed, -1 can't. Members' `limit` parameter of the
    // Xbox 360 build is left out: every PC use limits.
    static __forceinline float NormalizeSignedInput(int value, int deadZone, int maximum) {
        if ((value < 0 ? -value : value) <= deadZone)
            return 0.0f;
        if (value >= 0)
            return static_cast<float>(value - deadZone) * (1.0f / static_cast<float>(maximum - deadZone));
        float normalized = static_cast<float>(value + deadZone) * (1.0f / static_cast<float>(maximum - deadZone));
        return normalized < -1.0f ? -1.0f : normalized;
    }
};
}  // namespace HID
