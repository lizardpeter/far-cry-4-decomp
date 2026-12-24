#pragma once
#include "code/engine/entity/entityevent.h"

class CEntityComponent;

class CEntityMoveEvent : public CEntityEvent {
    DECLARE_NOMAD_OBJECT(CEntityMoveEvent, CEntityEvent)

    __forceinline CEntityMoveEvent() : m_componentToIgnore(nullptr) {}
    __forceinline const CEntityComponent* GetComponentToIgnore() const { return m_componentToIgnore; }
    __forceinline void SetComponentToIgnore(CEntityComponent* component) { m_componentToIgnore = component; }

    CEntityComponent* m_componentToIgnore;  // the one that did it, and knows
};
FC4_SIZE(CEntityMoveEvent, 0x28);
