// CEntityIDGenerator: where entity IDs come from.
//   bit 63       set: made while the game ran. Placed entities have the editor's IDs, with it clear
//   bits 31..62  the time, in seconds
//   bits 8..30   a counter
//   bits 0..7    the network peer that made it, 0 without one
// IDs below 2^32 are temporary: they stand for none that lasts.
#pragma once
#include "code/engineservices/entity/entityid.h"

class CEntityIDGenerator {
public:
    __forceinline CEntityIDGenerator() : m_NextID(0), m_localPeerId(0xFF) {}
    virtual ~CEntityIDGenerator();
    virtual EntityId GetNewId();

    void SetLocalPeerId(unsigned char id);
    bool IsTemporary(EntityId id);
    uint32 GetCurrentIDCounter() const;
    void SetCurrentIDCounter(uint32 counter);

private:
    uint32 m_NextID;
    unsigned char m_localPeerId;  // 0xFF for none
};
FC4_SIZE(CEntityIDGenerator, 0x10);
