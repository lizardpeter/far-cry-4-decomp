#pragma once
#include "code/core/containers/vectormap.h"

class EntityId {
public:
    __forceinline EntityId(uint64 id) : m_id(id) {}
    __forceinline bool operator==(const EntityId& other) const { return m_id == other.m_id; }
    __forceinline bool operator<(const EntityId& other) const { return m_id < other.m_id; }

    uint64 m_id;
};
FC4_SIZE(EntityId, 8);

// Replaces the entity IDs that were given new values while a level or an archetype is loaded.
class CEntityIdPatcher {
public:
    using IdsTable = ndVectorMap<EntityId, EntityId>;  // our name

    static void AddIdsTable(const IdsTable& idsTable);
    static void RemoveIds(const IdsTable& idsTable);
    static EntityId Patch(EntityId id);

private:
    static const IdsTable* ms_idsTable;  // the current one: there is only one at a time
};
