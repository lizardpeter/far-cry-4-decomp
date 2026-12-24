// CEntityComponent: one ability of an entity (being drawn, colliding, carrying a camera). See docs/entities.md.
#pragma once
#include "code/engineservices/entity/entityproxy.h"
#include "code/engineservices/nomadobject/dynamictype.h"
#include "code/engineservices/nomadobject/nomadobject.h"

class CBaseErrorReport_Legacy;
class CEntity;
class CEventClientDef;
class CPhysSimulationList;
class CResourceContainer;

enum EEntityUpdateFlags {
    EEntityUpdateFlags_None = 0,
    EEntityUpdateFlags_PrePhysics = 1,
    EEntityUpdateFlags_PostPhysics = 2,
    EEntityUpdateFlags_All = 3,
};
enum EEntityUpdateStep {
    EEntityUpdateStep_PrePhysics,  // 1 << step is its EEntityUpdateFlags
    EEntityUpdateStep_PostPhysics,
};
enum EResourceDep {
    eResourceDep_Invalid = 0,
    eResourceDep_Normal = 1,
    eResourceDep_Full = 2,
    eResourceDep_InstallPackage = 4,
    eResourceDep_NextGenOnly = 8,
    eResourceDep_PreloadHack = 0x10,
    eResourceDep_Export = 0x100,
    eResourceDep_RunTime = 0x200,
    eResourceDep_ExportNextGenOnly = eResourceDep_Export | eResourceDep_NextGenOnly,
};

class CEntityComponent : public CNomadObject {
    DECLARE_NOMAD_OBJECT(CEntityComponent, CNomadObject)

    CEntityComponent();
    ~CEntityComponent() override;

    static bool IsAScriptKindOf(int scriptTag);
    static void s_CreateEventClientDef(CEventClientDef* def);
    FC4_EXTERN_MEMBER CEventClientDef ms_eventDef;  // empty: a component on its own takes no events
    FC4_EXTERN_MEMBER bool ms_eventDefInitiated;

    virtual CEventClientDef* PrivateGetEventClientDef();
    virtual void SetEntity(TEntityHandle<CEntity> entity);
    // In this order from an entity's birth: Init when it is added, OnSpawn when the entity is initialized, FinalizeLoad
    // and then Finalize once its resources are there.
    virtual void Init();
    virtual void OnSpawn();
    virtual bool FinalizeLoad();
    virtual void Finalize();
    virtual bool CanFinalizeOnLoad();  // when added to an entity that is loaded already
    // And to its end.
    virtual void UnloadAsynchData();
    virtual void PreUnload();
    virtual void ShutDown();
    virtual void Reset();
    virtual void SetIsVisible(bool visible);
    virtual bool GetIsVisible() const;
    virtual void SetIsActiveInTheEditor(bool active);  // follows CEntity::SetShouldUpdate
    virtual void OnMarkAsGarbage();
    virtual bool PreSave();
    virtual bool CanBeInsertedIntoCluster() const;
    virtual void SetupDynamicFromSource(const CEntityComponent* source);
    virtual bool SimulationEnabled() const;
    virtual void StartOrStopSimulation(bool start, CPhysSimulationList& list);
    virtual void DestroySimulation();
    virtual const char* GetAliasName() const;
    virtual bool CanSave();
    virtual void Validate(CBaseErrorReport_Legacy& report);
    virtual void GetResourceDep(CResourceContainer* container, EResourceDep dep);
    virtual void CheckEntityNodeLegacyData(const XmlConstNodeRef& xmlNode);
    virtual void ApplyDefaultUpdateFlag();
    // There is no virtual Update: a class that has one registers it with CEntityUpdateManager.

    __forceinline const TEntityHandle<CEntity>& GetEntity() const { return m_entity; }
    bool HasAliasName() const;
    void SetInjected(bool injected);
    bool HasBeenInjected() const;
    __forceinline bool IsDynamic() const { return m_dynamic; }
    __forceinline void SetDynamic(bool dynamic) { m_dynamic = dynamic; }
    void SetUpdateFlags(unsigned int updateFlags);  // EEntityUpdateFlags: the steps it takes part in
    __forceinline unsigned int GetUpdateFlags() const { return m_updateFlags; }

private:
    void SetObjectTypeNameThis(const char* name);
    const char* GetObjectTypeNameThis() const;
    bool GetHasAliasName() const;
    void SetHasAliasName(bool has);

public:  // protected in the original; public here so that inlined callers can be written
    TEntityHandle<CEntity> m_entity;
    unsigned char m_dynamic : 1;  // added while the game ran, not by the archetype
    unsigned char m_hasBeenInjected : 1;
    unsigned char m_updateFlags : 2;
    unsigned char __pad__ : 4;
};
FC4_OFFSET(CEntityComponent, m_entity, 8);
FC4_SIZE(CEntityComponent, 0x18);
