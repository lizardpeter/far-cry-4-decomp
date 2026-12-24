#pragma once
#include "code/core/containers/vectormap.h"
#include "code/engineservices/entity/entityid.h"

// Replaces the entity IDs that were given new values while a level or an archetype is loaded.
class CEntityIdPatcher {
public:
    using IdsTable = ndVectorMap<EntityId, EntityId>;  // our name

    static void AddIdsTable(const IdsTable& idsTable);
    static void RemoveIds(const IdsTable& idsTable);
    static EntityId Patch(EntityId id);
    static __forceinline const IdsTable* GetIdsTable() { return ms_idsTable; }  // our name

private:
    static const IdsTable* ms_idsTable;  // the current one: there is only one at a time
};
