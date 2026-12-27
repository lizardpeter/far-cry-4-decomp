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
            x = x / length * value;
            y = y / length * value;
        }
        strongest[0] = x;
        strongest[1] = y;
    }
    return isAny;
}

// P0158. How the player's move input went in the time of this frame. The keys that the frame itself shows can differ from
// all of it at the end: a press that was over before the frame saw it counts as down until the next one.
static void NoteMoveInput(CInputController& controller) {
    g_moveInput.frame = CTimer::GetInstance()->GetFrameCounter();
    g_moveInput.count = 0;
    unsigned int count;
    const KeyMoment* keys = GetKeyMoments(count);
    if (!count || !HID::InputMapper::GetInstance())
        return;
    for (uint32 b = 0; b < controller.m_HIDSignalBloc.Size(); ++b) {
        const CInputController::SHIDSignalBloc& bloc = controller.m_HIDSignalBloc[b];
        if (bloc.m_Signal != MOVE || bloc.m_IgnoreCount || !GetPair(bloc, g_moveInput.sent))
            continue;
        for (unsigned int i = 0; i <= count; ++i) {
            ShowKeysAfter(i);
            MoveMoment& moment = g_moveInput.moments[i];
            moment.share = i ? keys[i - 1].share : 0.0f;
            GetPair(bloc, moment.axis);
        }
        ShowKeysOfFrame();
        g_moveInput.count = count + 1;
        return;
    }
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
    float curveEnd = g_MouseCurveMultiplayer;
    g_MouseCurveMultiplayer = 0.0f;
    bool accelerationOn = m_mouseAccelerationOn;
    m_mouseAccelerationOn = false;
    OriginalUpdate(this, context, terminalIsActive);
    m_mouseAccelerationOn = accelerationOn;
    g_MouseCurveMultiplayer = curveEnd;
    NoteMoveInput(*this);
}
