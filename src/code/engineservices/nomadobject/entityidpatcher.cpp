#include "code/engineservices/nomadobject/entityidpatcher.h"

const CEntityIdPatcher::IdsTable* CEntityIdPatcher::ms_idsTable = nullptr;

// 1800BAC30  code/engineservices/nomadobject/entityidpatcher.cpp:7
void CEntityIdPatcher::AddIdsTable(const IdsTable& idsTable) { ms_idsTable = &idsTable; }

// 1800BAC40  code/engineservices/nomadobject/entityidpatcher.cpp:13
void CEntityIdPatcher::RemoveIds(const IdsTable&) { ms_idsTable = nullptr; }

// 1800C94A0  code/engineservices/nomadobject/entityidpatcher.cpp:19
EntityId CEntityIdPatcher::Patch(EntityId id) {
    if (ms_idsTable) {
        auto* found = ms_idsTable->Find(id);
        if (found != ms_idsTable->End())
            return found->second;
    }
    return id;
}
