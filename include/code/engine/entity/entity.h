// code/engine/entity/entity.h (partial)
#pragma once
#include "code/core/math/matrix.h"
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
    __forceinline const Matrix44_tpl<float>& GetWorldMatrix() const { return m_worldMatrix; }
    __forceinline bool IsBoundWithOwnAngles() const {  // our name
        return m_binding && m_binding->unk_E9 && m_binding->unk_EC == 1;
    }
    bool IsOkToUpdate() const;
    bool IsBound() const;
    ndVec_tpl<float, 3> GetPos() const;
    ndAngle3<float> GetAngles() const;
    void SetLocalPos(const ndVec_tpl<float, 3>& pos);
    void SetLocalAngles(const ndAngle3<float>& angles);
    // Attaches child to a bone of this entity.
    void Bind(TEntityHandle<CEntity> child, const CStringID& boneName, unsigned int id, bool keepTransform, unsigned int flags);
    bool Unbind(EntityId child, unsigned int flags);

    EntityId m_ID;
    char unk_10[8];
    CEntityProxy* m_proxy;
    Matrix44_tpl<float> m_worldMatrix;  // our name
    char unk_60[0x10];
    struct SBinding {  // our names
        char unk_0[0xE9];
        bool unk_E9;
        int unk_EC;
    };
    SBinding* m_binding;
};
FC4_OFFSET(CEntity, m_proxy, 0x18);
FC4_OFFSET(CEntity, m_worldMatrix, 0x20);
FC4_OFFSET(CEntity, m_binding, 0x70);
FC4_OFFSET(CEntity::SBinding, unk_EC, 0xEC);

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
