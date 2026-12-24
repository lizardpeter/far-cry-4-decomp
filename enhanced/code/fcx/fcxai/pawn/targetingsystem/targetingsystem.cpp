#include "code/fcx/fcxai/pawn/targetingsystem/targetingsystem.h"
#include "code/engineservices/timer/timer.h"

// P0036. 181745A80
// The first update of an AI pawn gets the time of a frame. The original takes the number of frames a second for it, as if
// a minute and more had passed, and longer at a higher frame rate.
void CTargetingSystem::Update() {
    if (m_owner->IsTargetingOff())
        return;
    const TEntityHandle<CEntity>& target = m_owner->GetPart()->GetTarget();
    const float now = CTimer::GetInstance()->GetGameTime();
    const bool first = m_lastUpdate < 0.0f;
    const float deltaTime = first ? CTimer::GetInstance()->GetFrameSysTime() : now - m_lastUpdate;
    if (first || m_forceUpdate || !target.GetPtr() || deltaTime >= m_updatePeriod) {
        m_lastUpdate = now;
        m_forceUpdate = false;
        UpdateInternal(deltaTime);
    }
}
