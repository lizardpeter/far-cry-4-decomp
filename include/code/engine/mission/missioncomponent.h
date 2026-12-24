// CMissionComponent: the mission layer an entity belongs to, and when it is loaded.
#pragma once
#include "code/engine/entity/component/entitycomponent.h"

class CMissionComponent : public CEntityComponent {
    DECLARE_NOMAD_OBJECT(CMissionComponent, CEntityComponent)

    static const CStringID& DefaultCategory();

    bool HasValidMissionLayer() const;
    __forceinline uint64 GetMissionLayerId() const { return m_missionLayerId; }
    __forceinline CStringID GetEntityLoadCategory() const { return m_entityLoadCategory; }
    __forceinline bool HasValidEntityLoadCategory() const { return m_entityLoadCategory.IsValid(); }

private:
    uint64 m_missionLayerId;
    CStringID m_entityLoadCategory;
};
FC4_SIZE(CMissionComponent, 0x28);
