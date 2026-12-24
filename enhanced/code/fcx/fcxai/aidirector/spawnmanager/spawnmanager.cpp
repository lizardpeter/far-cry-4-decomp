#include "code/fcx/fcxai/aidirector/spawnmanager/spawnmanager.h"
#include "code/engineservices/timer/timer.h"
#include "framepacing/framerate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateAggressiveDespawning, "?UpdateAggressiveDespawning@CSpawnManager@@AEAAXXZ",
             CSpawnManager* self);

// P0034. 1815B9AA0
// While the budget is exceeded the distances at which others may be removed shrink by 4% a frame in the original: to a
// third in a second at 30 fps, in a thirtieth of that at 1000.
void CSpawnManager::UpdateAggressiveDespawning() {
    float before[kSpawnTypes];
    for (int i = 0; i < kSpawnTypes; ++i)
        before[i] = m_spawnTypes[i].m_aggressiveFactor;
    OriginalUpdateAggressiveDespawning(this);
    const float kept = 1.0f - ShareForFrame(0.04, CTimer::GetInstance()->GetFrameGameTime());
    for (int i = 0; i < kSpawnTypes; ++i)
        if (m_spawnTypes[i].m_aggressiveFactor != 1.0f)  // else it was let go
            m_spawnTypes[i].m_aggressiveFactor = before[i] * kept;
}
