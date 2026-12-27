#include "code/engine/entity/entity.h"
#include "code/engine/entity/entityupdatemanager.h"
#include "framepacing/framerate.h"

// P0166 (B0241). 1806FCA20
// The 30 updates that a woken entity stays awake for are the consoles' second: they are counted 30 times a second now.
void CEntity::Update(float, EEntityUpdateFlags) {
    const int passed = g_thirtiethsOfFrame;
    if (m_awakeCounter == 0 || passed == 0)
        return;
    m_awakeCounter = m_awakeCounter > passed ? m_awakeCounter - passed : 0;
    if (m_awakeCounter == 0 && IsSleeping())
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
}
