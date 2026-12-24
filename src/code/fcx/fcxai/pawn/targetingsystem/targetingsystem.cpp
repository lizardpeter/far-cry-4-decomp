// code/fcx/fcxai/pawn/targetingsystem/targetingsystem.cpp (partial)
#include "code/fcx/fcxai/pawn/targetingsystem/targetingsystem.h"
#include "code/engineservices/timer/timer.h"

// 181745A80  code/fcx/fcxai/pawn/targetingsystem/targetingsystem.cpp:230  The first time, the frame rate is taken for the
// frame time.
void CTargetingSystem::Update() {
    if (m_owner->IsTargetingOff())
        return;
    const TEntityHandle<CEntity>& target = m_owner->GetPart()->GetTarget();
    const float now = CTimer::GetInstance()->GetGameTime();
    const float deltaTime = m_lastUpdate >= 0.0f ? now - m_lastUpdate : CTimer::GetInstance()->GetFrameRate();
    if (m_forceUpdate || !target.GetPtr() || deltaTime >= m_updatePeriod) {
        m_lastUpdate = now;
        m_forceUpdate = false;
        UpdateInternal(deltaTime);
    }
}
