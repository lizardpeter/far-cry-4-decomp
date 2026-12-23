// code/engine/entity/entity.h (partial)
#pragma once
#include "code/core/math/angle3.h"
#include "code/engine/entity/entitycomponent.h"

class CBaseEvent;

class CEntity : public CDynamicType {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    virtual void unk_v10();
    virtual void unk_v18();
    virtual void Initialize();
    virtual bool PreSave();
    virtual bool unk_v30();
    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual void ShutDown();
    virtual void Reset();
    virtual void DestroyForReload();
    virtual void OnEvent(const CBaseEvent& event);

    CEntityComponent* GetComponent(const CStringID& type) const;
    template <typename T, int LEVEL>
    __forceinline T* GetComponent() const {
        return static_cast<T*>(GetComponent(T::GetClassHierarchyInfo()->m_hierarchy[LEVEL]));
    }
    bool IsOkToUpdate() const;
    ndVec_tpl<float, 3> GetPos() const;
    void SetLocalPos(const ndVec_tpl<float, 3>& pos);
    void SetLocalAngles(const ndAngle3<float>& angles);
    // Attaches child to a bone of this entity.
    void Bind(TEntityHandle<CEntity> child, const CStringID& boneName, unsigned int id, bool keepTransform, unsigned int flags);
    bool Unbind(EntityId child, unsigned int flags);

    EntityId m_ID;
    char unk_10[8];
    CEntityProxy* m_proxy;
};
FC4_OFFSET(CEntity, m_proxy, 0x18);

// code/engine/entity/entitysystem.h
class CEntitySystem {
public:
    static __forceinline CEntitySystem* GetInstance() { return ms_instance; }
    __forceinline TEntityHandle<CEntity> GetEntity(EntityId id) {
        TEntityHandle<CBaseEntity> handle = GetGenericEntity(CEntity::GetClassHierarchyInfo()->m_hierarchy[2], id);
        const CEntity* entity = reinterpret_cast<const CEntity*>(handle.GetPtr());
        return TEntityHandle<CEntity>(entity ? entity->m_proxy : CEntityProxy::GetInvalidProxy());
    }
    TEntityHandle<CBaseEntity> GetGenericEntity(const CStringID& type, EntityId id);

protected:
    FC4_EXTERN_MEMBER CEntitySystem* ms_instance;
};
