// CInputController: turns the controls of HID::InputMapper into the actions of ActionMaps\HIDInputMap.xml (partial).
#pragma once
#include "code/engineservices/input/hid/hidinputmapper.h"

class CEntityArchetypeId {
public:
    __forceinline CEntityArchetypeId() : m_id(0) {}
    __forceinline CEntityArchetypeId(const CEntityArchetypeId& id) : m_id(id.m_id) {}

    uint64 m_id;
};

// code/engineservices/curveobj.h (partial)
class CCurveObj {
public:
    float GetValue(float x) const;
};

// code/engine/curvemgr.h (partial)
class TCurveHandle {
public:
    TCurveHandle(CEntityArchetypeId id);
    __forceinline TCurveHandle(const TCurveHandle& h) : m_curveId(h.m_curveId), m_curvePtr(h.m_curvePtr) {}
    __forceinline const CCurveObj* GetPtr() const { return m_curveId.m_id && m_curvePtr ? *m_curvePtr : nullptr; }

    CEntityArchetypeId m_curveId;
    CCurveObj** m_curvePtr;
};
FC4_SIZE(TCurveHandle, 0x10);

// Up to three axes, after and before curves, dead zones and sensitivity.
class CInputAxisValue {
public:
    enum { MAX_AXIS = 3 };

    __forceinline CInputAxisValue() : m_axisValue{}, m_rawAxisValue{}, m_usedAxis(0) {}
    __forceinline CInputAxisValue(float value, float raw) : m_axisValue{value}, m_rawAxisValue{raw}, m_usedAxis(1) {}
    __forceinline CInputAxisValue(float x, float y, float rawX, float rawY)
        : m_axisValue{x, y}, m_rawAxisValue{rawX, rawY}, m_usedAxis(2) {}
    __forceinline float GetRawAxisValue(uint32 axis) const { return axis < m_usedAxis ? m_rawAxisValue[axis] : 0.0f; }

    float m_axisValue[MAX_AXIS];
    float m_rawAxisValue[MAX_AXIS];
    uint32 m_usedAxis;
};

class CActionValue {
public:
    __forceinline CActionValue() : m_signal(~0u), m_isMouseInput(false) {}
    __forceinline CActionValue(uint32 signal, const CInputAxisValue& value)
        : m_signal(signal), m_axisValue(value), m_isMouseInput(false) {}

    uint32 m_signal;  // a CStringID
    CInputAxisValue m_axisValue;
    HID::CInputDeviceHandle m_deviceHandle;
    bool m_isMouseInput;
};
FC4_SIZE(CActionValue, 0x2C);

class IInputCommand {
public:
    virtual ~IInputCommand();
    virtual void Execute(const CActionValue& action, bool processGameplay) = 0;
};

class CInputUpdateContext;

class CInputController {
public:
    // One Binding of the map.
    struct SHIDSignalMap {
        enum EActionType {
            Pressed,
            Released,
            Hold,
            HoldRepeat,
            UpdateSingle,
            UpdatePair,  // "update" and "updatemouse" of two inputs
            UpdateSingleAlways,
            UpdatePairAlways,
            Click,
            ReleasedAfterHold,
            ReleasedBeforeHold,
            Touched,
            Voice,
            DevicePressed,
        };
        enum EControlType { X360, Mouse, PS3, VoiceController };
        struct SParam {
            bool m_accelerating;
            float m_startTime;
            float m_accelerationFactor;
            float m_sensitivity;
            float m_deadZone;
            float m_outerDeadZone;
            float m_axisDeadZone;
            float m_maxOutput;
        };

        __forceinline TCurveHandle GetCurve() const {  // our name
            return m_curveIds.Size() ? m_curveIds[0] : TCurveHandle(CEntityArchetypeId());
        }
        static float NormalizeInputs(const float deadZone, const float outerDeadZone, const float axisDeadZone,
                                     float& x, float& y);

        EActionType m_action;
        HID::ClientType m_priority;
        EControlType m_type;
        ndVector<uint32> m_inputControlHandle;
        SParam m_param;
        float m_holdCount;
        float m_clickCount;
        float m_lastX;
        float m_lastY;
        bool m_consumed;  // for the updates: the last value was sent
        ndVector<int> m_controlIds;
        ndVector<void*> m_curveArchetypeName;
        ndVector<TCurveHandle> m_curveIds;
    };

    // The Bindings of one signal.
    struct SHIDSignalBloc {
        ndVector<SHIDSignalMap> m_HIDSignalMap;
        uint32 m_Signal;  // a CStringID
        uint32 m_IgnoreCount;
        bool m_isActive;
    };

    void Update(CInputUpdateContext* context, unsigned int terminalIsActive);
    void ReloadInputXMLFile();

private:
    void ProcessUIInput(uint32 terminalIsActive);

    FC4_EXTERN_MEMBER uint32 ms_VoiceControllerIndex;

public:
    char unk_0[0x48];
    IInputCommand* m_inputCommand;
    char unk_50[0x110 - 0x50];
    bool m_isTouchpadEnabled;
    char unk_111[0x138 - 0x111];
    float m_mouseSensitivity;
    float m_mouseAcceleration;  // our name, as the next: from CProfileSpecificGameConfig
    bool m_mouseAccelerationOn;
    float m_autoRepeatDelay;
    bool m_processUiInputs;
    char unk_149[0x1B8 - 0x149];
    ndVector<SHIDSignalBloc> m_HIDSignalBloc;
    char unk_1C8[0x1B20 - 0x1C8];
    SHIDSignalMap::EControlType m_lastMovedPairInputType;
};
FC4_SIZE(CInputController::SHIDSignalMap, 0x88);
FC4_SIZE(CInputController::SHIDSignalBloc, 0x20);
FC4_OFFSET(CInputController, m_mouseAcceleration, 0x13C);
FC4_OFFSET(CInputController, m_processUiInputs, 0x148);
FC4_OFFSET(CInputController, m_HIDSignalBloc, 0x1B8);
