#include "code/engine/input/inputcontroller.h"
#include "code/engineservices/timer/timer.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z", CInputController* self,
             CInputUpdateContext* context, unsigned int terminalIsActive);

FC4_EXTERN_STATIC(float, g_MouseCurveMultiplayer);  // counts in one frame up to which the mouse curve applies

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
}
