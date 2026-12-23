// code/engine/input/inputcontroller.cpp (partial): the controls' values made into actions, once a frame
#include "code/engine/input/inputcontroller.h"

extern "C" float powf(float x, float y);
FC4_CRT float sqrtf(float x);

class CTimer {
public:
    float GetFrameGameTime() const;

protected:
    FC4_EXTERN_MEMBER CTimer* ms_instance;
    friend class CInputController;
};

// 182C25158  Counts in one frame: the end of the mouse curve.
FC4_EXTERN_STATIC(float, g_MouseCurveMultiplayer);

namespace {
constexpr float ReferenceActionHoldTime = 0.4f;
constexpr float ReferenceClickTime = 0.35f;

__forceinline float Sign(float x) { return x < 0.0f ? -1.0f : 1.0f; }
__forceinline float Clamp01(float x) { return x <= 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

// The strongest value among the bindings of a signal. Ours: the original has it in place.
class StrongestAction {
public:
    __forceinline void Offer(const CActionValue& action) {
        if (m_hasValue && !IsStronger(action.m_axisValue, m_action.m_axisValue))
            return;
        m_hasValue = true;
        m_action = action;
    }

    bool m_hasValue = false;
    CActionValue m_action;

private:
    static __forceinline bool IsStronger(const CInputAxisValue& a, const CInputAxisValue& b) {
        for (uint32 axis = 0; axis < CInputAxisValue::MAX_AXIS; ++axis) {
            if (__builtin_fabsf(a.GetRawAxisValue(axis)) > __builtin_fabsf(b.GetRawAxisValue(axis)))
                return true;
        }
        return false;
    }
};

// ndVectorOnStack<CActionValue, 128>. Ours.
class ActionsOnStack : public ndVector<CActionValue> {
public:
    __forceinline ActionsOnStack() {
        m_data = reinterpret_cast<CActionValue*>(m_storage);
        m_properties.m_size = 0;
        m_properties.m_external = 1;
        m_properties.m_exponent = 0;
        m_properties.m_mantissa = CAPACITY;
    }
    __forceinline ~ActionsOnStack() { ClearAndFree(); }
    __forceinline void Add(const CActionValue& action) {
        CActionValue* to = End();
        if (m_properties.m_size + 1 > m_properties.GetCapacity()) {
            ndVectorHelper helper;
            helper.m_data = reinterpret_cast<unsigned char**>(&m_data);
            helper.m_container = this;
            helper.m_smallVectorProperties = nullptr;
            helper.m_bigVectorProperties = &m_properties;
            helper.m_size = sizeof(CActionValue);
            to = reinterpret_cast<CActionValue*>(helper.MoreItems(reinterpret_cast<unsigned char*>(to), 1, 4));
        } else {
            ++m_properties.m_size;
        }
        *to = action;
    }

private:
    enum { CAPACITY = 128 };
    alignas(16) char m_storage[CAPACITY * sizeof(CActionValue)];
};
}  // namespace

// Inlined in the PC build, where the result is wanted too: the length of (x, y), 0 inside a dead zone. The dead zone is
// round, then square: an axis can't pass what it has beyond its own.
__forceinline float CInputController::SHIDSignalMap::NormalizeInputs(const float deadZone, const float outerDeadZone,
                                                                    const float axisDeadZone, float& x, float& y) {
    float rawX = x, rawY = y;
    float magnitude = sqrtf(rawY * rawY + rawX * rawX);
    if (magnitude <= 0.0f) {
        x = 0.0f;
        y = 0.0f;
    } else if (outerDeadZone > 0.0f) {
        float inverse = 1.0f / magnitude;
        float share = Clamp01((magnitude - deadZone) / (outerDeadZone - deadZone));
        x = share * (inverse * rawX);
        y = share * (inverse * rawY);
    }
    float length = sqrtf(y * y + x * x);
    float limitX = __builtin_fabsf(rawX) - axisDeadZone;
    if (limitX <= 0.0f)
        limitX = 0.0f;
    float range = 1.0f / (outerDeadZone - axisDeadZone);
    limitX *= range;
    float limitY = __builtin_fabsf(rawY) - axisDeadZone;
    if (limitY <= 0.0f)
        limitY = 0.0f;
    limitY *= range;
    x = Sign(rawX) * (limitX >= __builtin_fabsf(x) ? __builtin_fabsf(x) : limitX);
    y = Sign(rawY) * (limitY >= __builtin_fabsf(y) ? __builtin_fabsf(y) : limitY);
    float limited = sqrtf(y * y + x * x);
    if (limited <= 0.0f)
        return 0.0f;
    float inverse = 1.0f / limited;
    x = x * inverse * length;
    y = y * inverse * length;
    return length;
}

// 18079E6D0  inputcontroller.cpp:2212
void CInputController::Update(CInputUpdateContext*, unsigned int terminalIsActive) {
    if (!m_inputCommand)
        return;
    if (HID::InputManager::IsReloadingHIDFileNeeded()) {
        ReloadInputXMLFile();
        HID::InputManager::ClearReloadingHIDFileNeeded();
    }
    if (m_processUiInputs)
        ProcessUIInput(terminalIsActive);
    HID::InputMapper* mapper = HID::InputMapper::GetInstance();
    if (!mapper)
        return;

    ActionsOnStack actions;
    float deltaTime = CTimer::ms_instance->GetFrameGameTime();
    uint32 blocCount = m_HIDSignalBloc.Size();
    for (uint32 b = 0; b < blocCount; ++b) {
        SHIDSignalBloc& bloc = m_HIDSignalBloc[b];
        if (bloc.m_IgnoreCount)
            continue;
        StrongestAction strongest;
        uint32 mapCount = bloc.m_HIDSignalMap.Size();
        for (uint32 m = 0; m < mapCount; ++m) {
            SHIDSignalMap& map = bloc.m_HIDSignalMap[m];
            const HID::ClientType client = map.m_priority;
            if (!mapper->DevicesAvailableTo(client))
                continue;
            switch (map.m_action) {
            case SHIDSignalMap::Pressed:
                if (mapper->IsControlPressed(client, map.m_inputControlHandle[0]))
                    strongest.Offer(CActionValue(bloc.m_Signal, CInputAxisValue(1.0f, 0.0f)));
                break;

            case SHIDSignalMap::Released:
            case SHIDSignalMap::ReleasedAfterHold:
            case SHIDSignalMap::ReleasedBeforeHold:
                if (mapper->IsControlReleased(client, map.m_inputControlHandle[0])) {
                    if (map.m_action == SHIDSignalMap::Released ||
                        (map.m_action == SHIDSignalMap::ReleasedAfterHold && map.m_holdCount >= ReferenceActionHoldTime) ||
                        (map.m_action == SHIDSignalMap::ReleasedBeforeHold && map.m_holdCount < ReferenceActionHoldTime))
                        strongest.Offer(CActionValue(bloc.m_Signal, CInputAxisValue()));
                    map.m_holdCount = 0.0f;
                } else if (mapper->IsControlDown(client, map.m_inputControlHandle[0])) {
                    map.m_holdCount += deltaTime;
                }
                break;

            case SHIDSignalMap::Hold:
            case SHIDSignalMap::HoldRepeat:
                if (mapper->IsControlDown(client, map.m_inputControlHandle[0])) {
                    if (map.m_holdCount < ReferenceActionHoldTime)
                        map.m_holdCount += deltaTime;
                    if (map.m_holdCount >= ReferenceActionHoldTime && !map.m_consumed) {
                        strongest.Offer(CActionValue(bloc.m_Signal, CInputAxisValue()));
                        if (map.m_action == SHIDSignalMap::Hold)
                            map.m_consumed = true;
                    }
                } else {
                    map.m_holdCount = 0.0f;
                    map.m_consumed = false;
                }
                break;

            case SHIDSignalMap::UpdateSingle:
            case SHIDSignalMap::UpdateSingleAlways: {
                float deadZone = map.m_param.m_deadZone;
                float outerDeadZone = map.m_param.m_outerDeadZone;
                float raw = mapper->GetControlValue(client, map.m_inputControlHandle[0]);
                if (map.m_action != SHIDSignalMap::UpdateSingleAlways && raw == map.m_lastX && map.m_consumed)
                    break;
                map.m_lastX = raw;
                map.m_consumed = true;
                TCurveHandle curve = map.GetCurve();
                float magnitude = __builtin_fabsf(raw);
                if (magnitude <= 0.0f)
                    magnitude = 0.0f;
                else if (outerDeadZone > 0.0f)
                    magnitude = Clamp01((magnitude - deadZone) / (outerDeadZone - deadZone)) * (magnitude / magnitude);
                float limited = magnitude * Sign(raw);
                float value = limited;
                if (const CCurveObj* curveObj = curve.GetPtr()) {
                    value = limited <= -1.0f ? -1.0f : limited > 1.0f ? 1.0f : limited;
                    if (__builtin_fabsf(value) > 0.0f)  // the curve is read at |value| - 1, below its start
                        value = curveObj->GetValue(__builtin_fabsf(value) - 1.0f) * Sign(value);
                }
                CActionValue action(bloc.m_Signal, CInputAxisValue(value, limited));
                action.m_isMouseInput = map.m_type == SHIDSignalMap::Mouse;
                strongest.Offer(action);
                break;
            }

            case SHIDSignalMap::UpdatePair:
            case SHIDSignalMap::UpdatePairAlways: {
                float rawX = mapper->GetControlValue(client, map.m_inputControlHandle[0]);
                float rawY = mapper->GetControlValue(client, map.m_inputControlHandle[1]);
                // The mouse's counts too: a frame with the same counts as the last one is taken for no change. The
                // signal then falls to another of its bindings, such as a stick at rest.
                if (map.m_action == SHIDSignalMap::UpdatePair && rawX == map.m_lastX && rawY == map.m_lastY &&
                    map.m_consumed)
                    break;
                map.m_lastX = rawX;
                map.m_lastY = rawY;
                map.m_consumed = true;
                float x = rawX, y = rawY;
                if (map.m_type == SHIDSignalMap::Mouse) {
                    float magnitude = sqrtf(rawY * rawY + rawX * rawX);  // counts in this frame
                    TCurveHandle curve = map.GetCurve();
                    m_lastMovedPairInputType = map.m_type;
                    const CCurveObj* curveObj = curve.GetPtr();
                    if (curveObj && magnitude > 0.0f && magnitude < g_MouseCurveMultiplayer) {
                        float scale = curveObj->GetValue(magnitude / g_MouseCurveMultiplayer) * g_MouseCurveMultiplayer /
                                      magnitude;
                        x *= scale;
                        y *= scale;
                    }
                    if (m_mouseAccelerationOn && magnitude > 0.0f) {
                        float scale = powf(magnitude, m_mouseAcceleration) / magnitude;
                        x *= scale;
                        y *= scale;
                    }
                    x *= map.m_param.m_sensitivity;
                    y *= map.m_param.m_sensitivity;
                } else {
                    float length = SHIDSignalMap::NormalizeInputs(map.m_param.m_deadZone, map.m_param.m_outerDeadZone,
                                                                  map.m_param.m_axisDeadZone, x, y);
                    if (length > 0.0f) {
                        m_lastMovedPairInputType = map.m_type;
                        TCurveHandle curve = map.GetCurve();
                        if (const CCurveObj* curveObj = curve.GetPtr()) {
                            float inverse = 1.0f / length;
                            float value = Clamp01(curveObj->GetValue(length));
                            x = x * inverse * value;
                            y = y * inverse * value;
                        }
                    }
                }
                CActionValue action(bloc.m_Signal, CInputAxisValue(x, y, rawX, rawY));
                action.m_isMouseInput = m_lastMovedPairInputType == SHIDSignalMap::Mouse;
                strongest.Offer(action);
                break;
            }

            case SHIDSignalMap::Click:
                if (mapper->IsControlDown(client, map.m_inputControlHandle[0])) {
                    map.m_clickCount += deltaTime;
                } else {
                    if (map.m_clickCount > 0.0f && map.m_clickCount < ReferenceClickTime)
                        strongest.Offer(CActionValue(bloc.m_Signal, CInputAxisValue()));
                    map.m_clickCount = 0.0f;
                }
                break;

            case SHIDSignalMap::Touched:
                if (m_isTouchpadEnabled && mapper->IsControlDown(client, map.m_inputControlHandle[0])) {
                    CActionValue action(bloc.m_Signal, CInputAxisValue(1.0f, 0.0f, 0.0f, 0.0f));
                    action.m_axisValue.m_axisValue[0] = mapper->GetControlValue(client, map.m_inputControlHandle[1]);
                    action.m_axisValue.m_axisValue[1] = mapper->GetControlValue(client, map.m_inputControlHandle[2]);
                    action.m_axisValue.m_rawAxisValue[0] = mapper->GetControlValue(client, map.m_inputControlHandle[1]);
                    action.m_axisValue.m_rawAxisValue[1] = mapper->GetControlValue(client, map.m_inputControlHandle[2]);
                    strongest.Offer(action);
                }
                break;

            case SHIDSignalMap::Voice:
                if (mapper->IsSignalTriggered(client, map.m_inputControlHandle[ms_VoiceControllerIndex]))
                    strongest.Offer(CActionValue(bloc.m_Signal, CInputAxisValue()));
                break;

            case SHIDSignalMap::DevicePressed:
                if (mapper->IsControlPressed(client, map.m_inputControlHandle[0])) {
                    CActionValue action(bloc.m_Signal, CInputAxisValue(1.0f, 0.0f));
                    action.m_deviceHandle = mapper->GetDeviceHandleFromInputHandle(map.m_inputControlHandle[0]);
                    strongest.Offer(action);
                }
                break;
            }
        }
        if (strongest.m_hasValue)
            actions.Add(strongest.m_action);
    }

    for (uint32 i = 0; i < actions.Size(); ++i)
        m_inputCommand->Execute(actions[i], true);
}
