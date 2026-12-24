// CEntity: anything placed in the world. It has an ID, a place and components; what it does is up to those. See
// docs/entities.md.
#pragma once
#include "code/core/basic/smartptr.h"
#include "code/core/containers/vector.h"
#include "code/core/math/aabbox.h"
#include "code/core/math/matrix.h"
#include "code/core/strings/pathid.h"
#include "code/engine/entity/baseentity.h"
#include "code/engine/entity/component/bindingcomponent.h"
#include "code/engine/entity/component/entitycomponent.h"
#include "code/engine/entity/entityinternalhelper.h"

class CBaseEvent;
class CDualBindingComponent;
class CEntityArchetypeRes;
class CEventBroadcaster;
class CEventClientBase;

class CEntity : public CBaseEntity {
    DECLARE_NOMAD_OBJECT(CEntity, CBaseEntity)

    CEntity();
    ~CEntity() override;

    // --- virtual, in the vtable's order. Most call the same function of each component
    void Initialize() override;  // OnSpawn for each component
    bool PreSave() override;
    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual void ShutDown();
    virtual void Reset();
    virtual void DestroyForReload();
    virtual void OnEvent(const CBaseEvent& event);
    virtual void GetResourceDep(CResourceContainer* container, EResourceDep dep);
    virtual void SetShouldUpdate(bool shouldUpdate);
    virtual bool FinalizeLoad();  // its resources are there: FinalizeLoad and Finalize for each component
    virtual void UnloadAsynchData();
    virtual void ApplyDefaultUpdateFlag();
    virtual void Validate(CBaseErrorReport_Legacy& report);
    virtual void OnEntityMove(CEntityComponent* component);

protected:
    virtual void PreLoad();

public:
    // --- the end of life
    void PreUnload();
    void MarkAsGarbage();  // it stays in memory until DestroyCondemnedEntities takes it
    void Destroy();  // deletes the components
    void SetRemoving(bool removing);
    __forceinline bool IsGarbage() const { return m_internBool.m_bGarbage; }
    __forceinline bool IsRemoving() const { return m_internBool.m_removing; }
    bool IsLoaded() const;  // finalized, or being finalized by the calling fiber

    // --- update. The flags are the entity's own; components have their own
    bool IsOkToUpdate() const;
    void SetUpdateFlags(unsigned int updateFlags);
    __forceinline unsigned int GetUpdateFlags() const { return m_internBool.m_updateFlags; }
    __forceinline bool ShouldUpdate() const { return m_internBool.m_shouldUpdate; }
    void SetSleep(bool sleep);
    __forceinline bool IsSleeping() const { return m_internBool.m_bSleeping; }
    void Awake();  // for 30 updates
    void OnRegisterForUpdate();

    // --- place
    __forceinline const Matrix44_tpl<float>& GetMatrix() const { return m_matrix; }
    void SetMatrix(const Matrix44_tpl<float>& matrix, CEntityComponent* component);  // component: who does it
    void UpdateWorldMatrix(const Matrix44_tpl<float>& matrix, CEntityComponent* component);  // the binding's changes
    ndVec_tpl<float, 3> GetPos() const;
    void SetPos(const ndVec_tpl<float, 3>& pos, CEntityComponent* component);
    void SetPos(ndVec_tpl<float, 3> pos);
    ndAngle3<float> GetAngles() const;
    void SetAngles(const ndAngle3<float>& angles, CEntityComponent* component);
    void SetAngles(ndAngle3<float> angles);
    Gear::Quaternion4<float> GetOrientation() const;
    void SetOrientation(const Gear::Quaternion4<float>& orientation, CEntityComponent* component);
    void SetPosAndAngles(const ndVec_tpl<float, 3>& pos, const ndAngle3<float>& angles, CEntityComponent* component);
    // Relative to the parent, if there is one. Without one, setting does nothing.
    ndVec_tpl<float, 3> GetLocalPos() const;
    void SetLocalPos(const ndVec_tpl<float, 3>& pos);
    ndAngle3<float> GetLocalAngles() const;
    void SetLocalAngles(const ndAngle3<float>& angles);
    void GetBBox(ndVec_tpl<float, 3>& min, ndVec_tpl<float, 3>& max) const;
    void GetLocalBBox(ndVec_tpl<float, 3>& min, ndVec_tpl<float, 3>& max) const;
    void SetLocalBBox(const ndVec_tpl<float, 3>& min, const ndVec_tpl<float, 3>& max, bool user);

    // --- hierarchy
    // Binds a child to this entity, or to a bone of it. flags: 1 the normal binding, 2 the dual one.
    void Bind(TEntityHandle<CEntity> child, const CStringID& boneName, unsigned int id, bool keepTransform, unsigned int flags);
    void Bind(EntityId child, const CStringID& boneName, unsigned int id, bool keepTransform, unsigned int flags);
    bool Unbind(EntityId child, unsigned int flags);
    bool IsBound() const;
    bool IsLogicalBound() const;
    __forceinline bool IsBoundWithOwnAngles() const {  // our name
        return m_bindingComponent && m_bindingComponent->m_isBound &&
               m_bindingComponent->m_bindingApplyType == CBindingComponent::BindingApplyType_PositionOnly;
    }
    TEntityHandle<CEntity> GetHierarchyRoot();
    void GetHierarchyEntities(ndVector<TEntityHandle<CEntity>>& entities);  // itself and all below
    void ComputeHierarchyLevel();
    unsigned int GetHierarchyLevel();  // 0 without a parent

    // --- components
    CEntityComponent* GetComponent(const CStringID& type) const;  // the first that is of the type or derived from it
    CEntityComponent* GetComponentNoLookup(const CStringID& type) const;
    template <typename T, int LEVEL>
    __forceinline T* GetComponent() const {
        return static_cast<T*>(GetComponent(T::GetClassHierarchyInfo()->m_hierarchy[LEVEL]));
    }
    template <typename T> __forceinline T* GetComponent() const {  // for classes with DECLARE_DYNAMIC_TYPE
        return GetComponent<T, T::eHierarchyLevel - 1>();
    }
    CEntityComponent* GetComponentByIndex(unsigned int index);
    __forceinline int GetComponentCount() const { return (int)m_components.Size(); }
    CEntityComponent* CreateComponent(const CStringID& type);
    CBindingComponent* CreateBindingComponent();
    void AddComponent(CEntityComponent* component);
    void AddAndInitComponent(CEntityComponent* component);
    // Deleted at once, or, unless `now` is set, when the updates of this step are done if it takes part in any.
    void RemoveComponent(CEntityComponent* component, bool now);
    void RemoveNullComponents();
    static void CreateAndSetupComponentsFromSource(const ndVector<CStringID>& types, const TEntityHandle<CEntity>& source,
                                                   TEntityHandle<CEntity> target);

    // --- events
    void AddEventClient(CEventClientBase* client);
    void RemoveEventClient(CEventClientBase* client);

    // --- resources, sectors, layers
    void SetEntityRes(CResourceContainer* resources);
    __forceinline CResourceContainer* GetEntityRes() const { return m_entityRes; }
    int AddResource(const CPathID& id, const CStringID& type);  // the number added: 1 or 0
    int AddResource(const char* path, const CStringID& type);
    uint64 GetArchetypeId() const;
    CPathID GetArchetypeResId() const;
    void SetArchetype(CEntityArchetypeRes* archetype);
    void SetArchetype(CPathID id);
    void UpdateSector();
    void AddToSecto(int sector);
    void RemoveFromSecto(int sector);
    __forceinline int GetCurSector() const { return m_curSector; }
    ndVec_tpl<float, 3> GetLogicalPos() const;  // of the topmost entity it is bound to
    int GetLogicalSector() const;
    void SetAlwaysLoaded(bool alwaysLoaded);
    __forceinline bool IsAlwaysLoaded() const { return m_internBool.m_bAlwaysLoaded; }
    CStringID GetCategoryId() const;
    uint64 GetEntityLayerId() const;
    void GetCategoryAndLayerId(CStringID& categoryId, uint64& layerId) const;

    // --- the rest
    __forceinline TEntityHandle<CEntity> GetHandle() const { return TEntityHandle<CEntity>::StaticCast(m_handle); }
    void SetIsVisible(bool visible);
    __forceinline bool IsVisible() const { return m_internBool.m_bIsVisible; }
    void SetIsLargeEntity(bool large);
    __forceinline bool HasDualComponent() const { return m_internBool.m_hasDualComp; }
    __forceinline bool IsBeingCreated() const {
        return m_internBool.m_isBeingSerialized || m_internBool.m_isBeingInitialized;
    }

private:
    void PostLoad();
    void InternalInitStep1();
    void InternalFinalizeStep1();
    void InternalFinalizeStep2();
    void InternBoolInit();
    void SetupEntityRes();
    CEntityComponent* CreateComponentFromFactory(CStringID type) const;
    bool GetIsLargeEntity() const;
    void SetIsStatic(bool isStatic);
    bool GetIsStatic() const;
    void SetWorldMatrix(const Matrix44_tpl<float>& matrix);
    const Matrix44_tpl<float>& GetWorldMatrix() const;
    unsigned int GetResourceCount() const;
    void SetResourceCount(unsigned int count);
    void SetArchetypeResId(CPathID id);

    static const uint32 kAwakeUpdates = 30;  // our name
    enum EBindFlags { eBind_Normal = 1, eBind_Dual = 2 };  // our names

    // Inlined in the original; some also exist out of line (our names).
    __forceinline bool IsBoundInline() const {
        return m_internBool.m_isBound && m_bindingComponent && !m_bindingComponent->IsLogicalBind();
    }
    __forceinline bool IsLogicalBoundInline() const {
        return m_internBool.m_isBound && m_bindingComponent && m_bindingComponent->IsLogicalBind();
    }
    bool IsLoadedInline() const;
    const CEntity* GetLogicalRoot() const;
    void OnComponentRemoved(CEntityComponent* component);
    CDualBindingComponent* GetOrCreateDualBinding();

public:  // protected in the original; public here so that inlined callers can be written
    struct CInternalBool {
        uint32 m_updateFlags : 2;
        uint32 m_bSleeping : 1;
        uint32 m_bIsLoaded : 1;
        uint32 m_bGarbage : 1;
        uint32 m_bUserLocalBBox : 1;
        uint32 m_bAlwaysLoaded : 1;
        uint32 m_bIsVisible : 1;
        uint32 m_isBound : 1;
        uint32 m_shouldUpdate : 1;
        uint32 m_isBeingInitialized : 1;
        uint32 m_initialized : 1;
        uint32 m_isStatic : 1;
        uint32 m_removing : 1;
        uint32 m_isCurSectorNeedToBeUpdated : 1;
        uint32 m_isInStartStopQueue : 1;
        uint32 m_doNotRecycle : 1;
        uint32 m_streamingTextureRes : 1;
        uint32 m_hasDualComp : 1;
        uint32 m_lockHiresCustom : 1;
        uint32 m_useComponentLookup : 1;
        uint32 m_isLargeEntity : 1;
        uint32 m_isBeingSerialized : 1;
        uint32 m_isSerialized : 1;
        uint32 m_isBeingFinalizedOnFiber : 1;
        uint32 m_isUpdateLimited : 1;
        uint32 m_wasNeverReady : 1;  // OnEntityReady hasn't been sent since it was loaded
        uint32 m_highPrio : 1;
        uint32 __pad__ : 4;
    };

    Matrix44_tpl<float> m_matrix;  // world space
    CInternalBool m_internBool;
    int m_curSector;                                      // -1 for none
    mutable CSmartPtr<CEntityComponentLookUp> m_componentLookUp;  // made when first needed
    CBindingComponent* m_bindingComponent;                // one of m_components, or null
    CAABBox m_vLocalBBox;
    CResourceContainer* m_entityRes;
    ndVector<CEntityComponent*> m_components;  // with nulls where one was removed
    CPathID m_archetypeResId;
    CEventBroadcaster* m_eventClients;  // others that want its events
    unsigned char m_emptyComponentSlotsCnt;
    unsigned char m_hierarchyLevel;
    unsigned short m_awakeCounter;  // updates until a sleeping entity is dropped from the lists again
};
FC4_OFFSET(CEntity, m_matrix, 0x20);
FC4_OFFSET(CEntity, m_internBool, 0x60);
FC4_OFFSET(CEntity, m_componentLookUp, 0x68);
FC4_OFFSET(CEntity, m_bindingComponent, 0x70);
FC4_OFFSET(CEntity, m_entityRes, 0x90);
FC4_OFFSET(CEntity, m_components, 0x98);
FC4_OFFSET(CEntity, m_awakeCounter, 0xBA);
FC4_SIZE(CEntity, 0xC0);

#include "code/engine/entity/entitysystem.h"
