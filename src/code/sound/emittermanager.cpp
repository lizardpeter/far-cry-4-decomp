// code/sound/emittermanager.cpp (partial)
#include "code/sound/emittermanager.h"

// 1804B9450  code/sound/emittermanager.cpp:179  Five emitters a frame, beginning with the last one of the frame before
void CSoundEmitterManager::UpdateObstruction(float deltaTime) {
    if (m_emitters.Size() == 0)
        return;
    m_mutex.Lock();
    uint32 index = m_lastUpdatedEmitterIndex < m_emitters.Size() ? m_lastUpdatedEmitterIndex : 0;
    const uint32 end = (index != 0 ? index : m_emitters.Size()) - 1;
    for (uint32 updated = 0; index != end && updated < MAX_EMITERS_TO_UPDATE;) {
        if (m_emitters[index].m_obstruct && m_emitters[index].m_playingSounds.Size() != 0) {
            m_emitters[index].m_emitter->UpdateObstruction(deltaTime);
            m_lastUpdatedEmitterIndex = index;
            ++updated;
        }
        if (++index == m_emitters.Size())
            index = 0;
    }
    m_mutex.Unlock();
}
