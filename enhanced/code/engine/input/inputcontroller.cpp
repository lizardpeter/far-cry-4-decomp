#include "code/engine/input/inputcontroller.h"
#include "code/engineservices/timer/timer.h"
#include "input/moments.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z", CInputController* self,
             CInputUpdateContext* context, unsigned int terminalIsActive);

FC4_EXTERN_STATIC(float, g_MouseCurveMultiplayer);  // counts in one frame up to which the mouse curve applies

MoveInput g_moveInput;
constexpr unsigned int MOVE = 0xEF3E3778;  // the signal `move`

// What the bindings of a signal that takes a pair come to now, as the original's Update works it out. The mapper would give
// the values that it keeps for the frame, so the controls are asked themselves.
static bool GetPair(const CInputController::SHIDSignalBloc& bloc, float (&strongest)[2]) {
    using Map = CInputController::SHIDSignalMap;
    HID::InputMapper* mapper = HID::InputMapper::GetInstance();
    float strongestRaw[2];
    bool isAny = false;
    for (uint32 m = 0; m < bloc.m_HIDSignalMap.Size(); ++m) {
        const Map& map = bloc.m_HIDSignalMap[m];
        if ((map.m_action != Map::UpdatePair && map.m_action != Map::UpdatePairAlways) || map.m_type == Map::Mouse ||
            !mapper->DevicesAvailableTo(map.m_priority))
            continue;
        float raw[2];
        for (uint32 axis = 0; axis < 2; ++axis) {
            HID::Controls::AbstractInput* control = mapper->GetControl(map.m_inputControlHandle[axis]);
            raw[axis] = control ? control->GetControlValue() : 0.0f;
        }
        if (isAny && __builtin_fabsf(raw[0]) <= __builtin_fabsf(strongestRaw[0]) &&
            __builtin_fabsf(raw[1]) <= __builtin_fabsf(strongestRaw[1]))
            continue;
        isAny = true;
        float x = strongestRaw[0] = raw[0], y = strongestRaw[1] = raw[1];
        float length = Map::NormalizeInputs(map.m_param.m_deadZone, map.m_param.m_outerDeadZone, map.m_param.m_axisDeadZone,
                                            x, y);
        TCurveHandle curve = map.GetCurve();
        const CCurveObj* curveObj = length > 0.0f ? curve.GetPtr() : nullptr;
        if (curveObj) {
            float value = curveObj->GetValue(length);
            value = value <= 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
            float inverse = 1.0f / length;
            x = x * inverse * value;
            y = y * inverse * value;
        }
        strongest[0] = x;
        strongest[1] = y;
    }
    return isAny;
}

// P0158. How the player's move input went in the time of this frame. The keys that the frame itself shows can differ from
// all of it at the end: a press that was over before the frame saw it counts as down until the next one.
static CInputController* s_controller;

static void NoteMoveInput(CInputController& controller) {
    g_moveInput.frame = CTimer::GetInstance()->GetFrameCounter();
    g_moveInput.count = 0;
    unsigned int count;
    const InputMoment* moments = GetInputMoments(count);
    if (!count || !HID::InputMapper::GetInstance())
        return;
    for (uint32 b = 0; b < controller.m_HIDSignalBloc.Size(); ++b) {
        const CInputController::SHIDSignalBloc& bloc = controller.m_HIDSignalBloc[b];
        if (bloc.m_Signal != MOVE || bloc.m_IgnoreCount || !GetPair(bloc, g_moveInput.sent))
            continue;
        for (unsigned int i = 0; i <= count; ++i) {
            ShowInputAfter(i);
            MoveMoment& moment = g_moveInput.moments[i];
            moment.share = i ? moments[i - 1].share : 0.0f;
            GetPair(bloc, moment.axis);
        }
        ShowInputOfFrame();
        g_moveInput.count = count + 1;
        return;
    }
}

// Whether one of a signal's bindings is down, among those that a change like this can send: a key, a button or a trigger.
static bool IsAnyDown(const CInputController::SHIDSignalBloc& bloc, SignalChange change, bool& isRelease) {
    using Map = CInputController::SHIDSignalMap;
    HID::InputMapper* mapper = HID::InputMapper::GetInstance();
    bool isDown = false;
    for (uint32 m = 0; m < bloc.m_HIDSignalMap.Size(); ++m) {
        const Map& map = bloc.m_HIDSignalMap[m];
        const bool isUpdate = map.m_action == Map::UpdateSingle || map.m_action == Map::UpdateSingleAlways;
        const bool isEvent = map.m_action == Map::Pressed || map.m_action == Map::Released;
        if ((change == SIGNAL_SENT ? !isEvent : !isUpdate) || !mapper->DevicesAvailableTo(map.m_priority))
            continue;
        if (map.m_action == Map::Released)
            isRelease = true;
        HID::Controls::AbstractInput* control = mapper->GetControl(map.m_inputControlHandle[0]);
        // a value is sent as 0 up to its dead zone
        isDown |= control && __builtin_fabsf(control->GetControlValue()) > (isUpdate ? map.m_param.m_deadZone : 0.5f);
    }
    return isDown;
}

bool GetSignalShare(unsigned int signal, SignalChange change, float& share) {
    unsigned int count;
    const InputMoment* moments = GetInputMoments(count);
    if (!count || !s_controller || !HID::InputMapper::GetInstance())
        return false;
    bool isKnown = false;
    for (uint32 b = 0; b < s_controller->m_HIDSignalBloc.Size(); ++b) {
        const CInputController::SHIDSignalBloc& bloc = s_controller->m_HIDSignalBloc[b];
        if (bloc.m_Signal != signal || bloc.m_IgnoreCount)
            continue;
        bool isRelease = change == SIGNAL_UP, wasDown = false;
        for (unsigned int i = 0; i <= count; ++i) {
            ShowInputAfter(i);
            const bool isDown = IsAnyDown(bloc, change, isRelease);
            if (i && isDown != wasDown && isDown != isRelease) {
                share = moments[i - 1].share;
                isKnown = true;
            }
            wasDown = isDown;
        }
        ShowInputOfFrame();
    }
    return isKnown;
}

// P0006 (B0012, B0013, B0014). 18079E6D0
// A mouse count turns the view by the same angle whatever came before it, however fast it came and at every frame rate.
// The original drops a movement equal to the last frame's, and scales movements under 40 counts a frame by a curve,
// down to 0.28, and by a power of itself if the profile has acceleration on. It still does all the work here: it is only told that no movement was sent yet and that the curve ends
// at 0 and acceleration is off. A mouse at rest stays "sent", so that a stick isn't taken for a mouse.
//
// B0017: how long a key is held for (0.4 s) or clicked (0.35 s) is counted in game time, which slow motion stretches. What
// that leaves out of a frame is added here, before the original adds its part.
void CInputController::Update(CInputUpdateContext* context, unsigned int terminalIsActive) {
    const CTimer* timer = CTimer::GetInstance();
    float gameTime = timer->GetFrameGameTime();
    float stretched = gameTime > 0.0f ? timer->GetFrameSysTimeNoSlowmo() - timer->GetFrameSysTime() : 0.0f;
    for (uint32 b = 0; b < m_HIDSignalBloc.Size(); ++b) {
        ndVector<SHIDSignalMap>& maps = m_HIDSignalBloc[b].m_HIDSignalMap;
        for (uint32 m = 0; m < maps.Size(); ++m) {
            SHIDSignalMap& map = maps[m];
            if (stretched > 0.0f) {
                if (map.m_holdCount > 0.0f)
                    map.m_holdCount += stretched;
                if (map.m_clickCount > 0.0f)
                    map.m_clickCount += stretched;
            }
            if (map.m_type == SHIDSignalMap::Mouse && map.m_action == SHIDSignalMap::UpdatePair &&
                (map.m_lastX != 0.0f || map.m_lastY != 0.0f))
                map.m_consumed = false;
        }
    }
    s_controller = this;  // the actions ask for their times
    float curveEnd = g_MouseCurveMultiplayer;
    g_MouseCurveMultiplayer = 0.0f;
    bool accelerationOn = m_mouseAccelerationOn;
    m_mouseAccelerationOn = false;
    OriginalUpdate(this, context, terminalIsActive);
    m_mouseAccelerationOn = accelerationOn;
    g_MouseCurveMultiplayer = curveEnd;
    NoteMoveInput(*this);
}
