// HID::Controls: what a control is made of (partial).
#pragma once
#include "code/engineservices/input/hid/hidinputmanager.h"

namespace HID {
namespace Controls {
class InputInfo;

class AbstractInput {
public:
    enum DefinitionFlags { DF_NONE };

    virtual ~AbstractInput();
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
};
}  // namespace Controls
}  // namespace HID
