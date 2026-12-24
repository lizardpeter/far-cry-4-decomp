// CEntityArchetypeRes: an entity's description from the library (partial).
#pragma once
#include "code/engine/entity/entityarchetypeid.h"
#include "code/engineservices/resources/resourcecontainer.h"

class CEntityArchetypeRes : public CResourceContainer {
    DECLARE_DYNAMIC_TYPE_(CEntityArchetypeRes, CResourceContainer::GetClassHierarchyInfo())
    enum { eHierarchyLevel = 3 };

    __forceinline CEntityArchetypeId GetArchetypeId() const { return m_archetypeId; }  // once it is loaded

private:
    void* m_nodeRef;                     // SerializableNodeRef
    const ISerializableNode* m_nodeArchetype;
    CEntityArchetypeId m_archetypeId;

    static __forceinline void CheckLayout() { FC4_OFFSET(CEntityArchetypeRes, m_archetypeId, 0x50); }
};
