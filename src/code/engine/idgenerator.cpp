#include "code/engine/idgenerator.h"
#include "external/gear/system/time.h"

// 18083BFB0  code/engine/idgenerator.cpp:28
EntityId CEntityIDGenerator::GetNewId() {
    const uint64 counter = m_NextID++;
    uint64 id = ((uint64)Gear::Time::Get() << 23 | counter) << 8;
    if (m_localPeerId != 0xFF)
        id |= m_localPeerId;
    return EntityId(id | 1ull << 63);
}

// 18083C020  code/engine/idgenerator.cpp:53
void CEntityIDGenerator::SetLocalPeerId(unsigned char id) { m_localPeerId = id; }

// 18083C030  code/engine/idgenerator.cpp:64
bool CEntityIDGenerator::IsTemporary(EntityId id) { return (id.GetUniqueID() & 0xFFFFFFFF00000000ull) == 0; }
