// Events sent to an entity.
#pragma once
#include "code/engineservices/engineevent.h"
#include "code/engineservices/entity/entityproxy.h"

class CEntity;

class CEntityEvent : public CBaseEvent {
    DECLARE_NOMAD_OBJECT(CEntityEvent, CBaseEvent)

    __forceinline CEntityEvent() {}
    __forceinline CEntityEvent(const char* name) : CBaseEvent(name) {}

    CBaseEvent* Clone() const override;
    void Send() override;
    __forceinline void SetTargetEntity(const EntityId& id) { m_targetEntityId = id; }
    const EntityId& GetTargetEntity() const;

private:
    CStringID PrivateGetEventID() const override;

protected:
    EntityId m_targetEntityId;
};
FC4_SIZE(CEntityEvent, 0x20);

// The entity is ready: its components' data has been loaded.
class CEntityFinalizeEvent : public CEntityEvent {
    DECLARE_NOMAD_OBJECT(CEntityFinalizeEvent, CEntityEvent)

    __forceinline CEntityFinalizeEvent(TEntityHandle<CEntity> entity) : CEntityEvent("Finalized"), m_entity(entity) {}

protected:
    TEntityHandle<CEntity> m_entity;  // our name
};
FC4_SIZE(CEntityFinalizeEvent, 0x28);
