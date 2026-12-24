// CEntityArchetypeId: which entry of the entity library an entity was made from.
#pragma once
#include "fc4.h"

class CEntityArchetypeId {
public:
    __forceinline CEntityArchetypeId() : m_id(0) {}
    __forceinline explicit CEntityArchetypeId(uint64 id) : m_id(id) {}
    __forceinline CEntityArchetypeId(const CEntityArchetypeId& id) : m_id(id.m_id) {}

    uint64 m_id;  // 0 for none
};
FC4_SIZE(CEntityArchetypeId, 8);
