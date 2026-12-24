// EntityId: 64 bits that name an entity for as long as the game, its saves and its network sessions last. What the bits
// say is in code/engine/idgenerator.h. See docs/entities.md.
#pragma once
#include "code/core/containers/hashmap.h"

class EntityId {
public:
    static const uint64 InvalidEntityId = ~0ull;

    __forceinline EntityId() : m_id(InvalidEntityId) {}
    __forceinline EntityId(uint64 id) : m_id(id) {}

    __forceinline bool IsValid() const { return m_id != InvalidEntityId; }
    __forceinline uint64 GetUniqueID() const { return m_id; }

    __forceinline bool operator==(const EntityId& other) const { return m_id == other.m_id; }
    __forceinline bool operator!=(const EntityId& other) const { return m_id != other.m_id; }
    __forceinline bool operator<(const EntityId& other) const { return m_id < other.m_id; }

    uint64 m_id;  // private in the original; public here so that inlined callers can be written
};
FC4_SIZE(EntityId, 8);

template <> class NomadDefaultHashFunctor<EntityId> {
public:
    __forceinline int operator()(const EntityId& id) const { return ndHash((int)id.GetUniqueID()); }
};
