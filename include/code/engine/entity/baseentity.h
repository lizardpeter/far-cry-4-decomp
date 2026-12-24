// CBaseEntity: what has an EntityId and a name.
#pragma once
#include "code/core/containers/string.h"
#include "code/engineservices/entity/entityproxy.h"
#include "code/engineservices/nomadobject/nomadobject.h"

class CBaseEntity : public CNomadObject {
    DECLARE_NOMAD_OBJECT(CBaseEntity, CNomadObject)

    __forceinline CBaseEntity() {}
    __forceinline ~CBaseEntity() override { CEntityProxy::OnEntityDestroy(m_ID, this); }

    FC4_EXTERN_MEMBER const char* g_kAttrName_EntityName;  // "hidName"
    FC4_EXTERN_MEMBER const char* g_kAttrName_EntityId;
    FC4_EXTERN_MEMBER const char* g_kAttrName_EntityClassId;

    virtual void Initialize();
    virtual bool PreSave();
    virtual bool IsSpawnFromWorld() const;

    __forceinline EntityId GetId() const { return m_ID; }
    __forceinline const ndStringBase<char>& GetName() const { return m_name; }
    void SetName(const ndStringBase<char>& name);
    __forceinline const TEntityHandle<CBaseEntity>& GetHandle() const { return m_handle; }
    // Gives it an ID, and a handle to itself, before it is in the system.
    __forceinline void SetId(EntityId id) {
        m_ID = id;
        m_handle = TEntityHandle<CBaseEntity>(CEntityProxy::GetEntityProxy(this, id));
    }
    // Changes the one it has.
    __forceinline void ChangeId(EntityId id) {
        CEntityProxy::OnEntityIdChange(m_ID, id, this);
        m_ID = id;
    }

private:
    EntityId GetSerializationId() const;
    void SetSerializationId(EntityId id);
    void SetObjectTypeIdThis(const CStringID& type);  // empty in this build
    const CStringID& GetObjectTypeIdThis() const;

public:  // protected in the original; public here so that inlined callers can be written
    EntityId m_ID;
    ndStringBase<char> m_name;
    TEntityHandle<CBaseEntity> m_handle;
};
FC4_OFFSET(CBaseEntity, m_ID, 8);
FC4_OFFSET(CBaseEntity, m_handle, 0x18);
FC4_SIZE(CBaseEntity, 0x20);
