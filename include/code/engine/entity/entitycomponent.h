// code/engine/entity/entitycomponent.h (partial: the virtual functions between GetHierarchyInfo and
// ApplyDefaultUpdateFlag aren't declared, so nothing here may construct a component or call one of its later ones)
#pragma once
#include "code/engineservices/entity/entityproxy.h"
#include "code/engineservices/nomadobject/dynamictype.h"

class CEntity;

enum EEntityUpdateFlags {
    EEntityUpdateFlags_None = 0,
    EEntityUpdateFlags_PrePhysics = 1,
    EEntityUpdateFlags_PostPhysics = 2,
    EEntityUpdateFlags_All = 3,
};

class CEntityComponent : public CDynamicType {
public:
    __forceinline const TEntityHandle<CEntity>& GetEntity() const { return m_entity; }

    TEntityHandle<CEntity> m_entity;
    unsigned char m_dynamic : 1;
    unsigned char m_hasBeenInjected : 1;
    unsigned char m_updateFlags : 2;  // EEntityUpdateFlags
    unsigned char __pad__ : 4;
};
FC4_SIZE(CEntityComponent, 0x18);
