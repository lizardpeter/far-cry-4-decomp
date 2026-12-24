// CEntitySystem: owns all entities. Creates and removes them, finds them by ID, and runs their updates. See
// docs/entities.md.
#pragma once
#include "code/core/basic/pooledfactory.h"
#include "code/core/basic/singleton.h"
#include "code/engine/entity/entity.h"
#include "code/engine/entity/entitysink.h"
#include "code/engine/entity/entityspawnparameters.h"
#include "code/engine/idgenerator.h"
#include "external/gear/container/list.h"
#include "external/gear/container/rbtree.h"

class CEntitySystemNetwork;

// Over the entities of all classes; it passes over the maps that are empty.
template <class Handle> class GenericEntityMapIterator {
public:
    typedef ndHashMap<EntityId, Handle> Map;  // our names
    typedef ndMap<CStringID, Map> Maps;

    __forceinline explicit GenericEntityMapIterator(Maps& maps) : m_map(maps.Begin()), m_maps(&maps) { FindNextGoodMap(); }
    __forceinline bool IsEnd() const { return m_map == m_maps->End(); }
    GenericEntityMapIterator& operator++();
    __forceinline const Handle& operator*() const { return m_entity->second; }

private:
    void FindNextGoodMap();

    typename Maps::Iterator m_map;
    typename Map::Iterator m_entity;
    Maps* m_maps;
};
FC4_SIZE(GenericEntityMapIterator<TEntityHandle<CBaseEntity>>, 0x20);

class CEntitySystem {
    FC4_SINGLETON(CEntitySystem)
    typedef ndHashMap<EntityId, TEntityHandle<CBaseEntity>> EntityMap;  // our names
    typedef ndMap<CStringID, EntityMap> EntityMaps;

    // --- once a frame
    void Update(float deltaTime, EEntityUpdateStep step);
    void DestroyCondemnedEntities(bool all);  // of the dead, as many as there is time for
    void ProcessEntitiesToSpawn();
    void ProcessEntitiesToRespawn();
    void NotifyUpdaterCompletion();  // deletes the components removed during the updates

    // --- creating
    // A new entity of a class, with a new ID when id isn't valid. The caller loads and initializes it.
    TEntityHandle<CBaseEntity> SpawnGenericEntity(const CStringID& type, EntityId id);
    bool IsEntityPendingSpawn(EntityId id) const;
    bool ChangeGenericEntityID(TEntityHandle<CBaseEntity> entity, EntityId newId);

    // --- finding
    // By class, or by a class it derives from, which looks through all classes.
    TEntityHandle<CBaseEntity> GetGenericEntity(const CStringID& type, EntityId id);
    template <class Handle> Handle GetGenericEntity(EntityId id) {
        return Handle::DynamicCast(GetGenericEntity(Handle::Type::GetClassTypeId(), id));
    }
    __forceinline TEntityHandle<CEntity> GetEntity(EntityId id) {  // our name: inlined, without looking at the class
        TEntityHandle<CBaseEntity> handle = GetGenericEntity(CEntity::GetClassHierarchyInfo()->m_hierarchy[2], id);
        const CBaseEntity* entity = handle.GetPtr();
        return TEntityHandle<CEntity>(entity ? entity->m_handle.m_entityProxy.m_entityProxy
                                             : CEntityProxy::GetInvalidProxy());
    }
    bool IsIDUsed(EntityId id);
    bool BeginEndGenericEntityIteratorSpecific(const CStringID& type, EntityMap::Iterator& begin, EntityMap::Iterator& end);

    // --- removing. During an update it is put off until the update is done
    void RemoveGenericEntity(TEntityHandle<CBaseEntity> entity);
    void RemoveGenericEntity(EntityId id);
    void RemoveEntityFromPendingSpawnLists(EntityId id);
    void CleanUp();  // removes everything

    // --- sinks. Changes take effect when no list of sinks is being called
    void SetSink(IEntitySystemSink* sink);
    void RemoveSink(IEntitySystemSink* sink);
    void OnEntityInitialize(TEntityHandle<CEntity> entity);
    void OnEntityFinalize(TEntityHandle<CEntity> entity);
    void OnEntityReady(TEntityHandle<CEntity> entity);
    void OnEntityUnload(TEntityHandle<CEntity> entity);

    void SetIDGenerator(CEntityIDGenerator* generator);
    __forceinline CEntityIDGenerator* GetIDGenerator() { return m_entityIDGenerator; }
    __forceinline CPooledFactory<CEntityComponent>& GetComponentFactory() { return m_componentFactory; }
    __forceinline CPooledFactory<CBaseEntity>& GetEntityFactory() { return m_entityFactory; }
    CEntitySystemNetwork* GetNetwork();
    __forceinline uint32 GetDeathRowSize() const { return m_deathRow.Size(); }
    __forceinline void AddComponentPendingRemove(CEntityComponent* component) { m_pendingRemoveComponents.Add(component); }

protected:
    CEntitySystem();
    virtual ~CEntitySystem();

private:
    typedef Gear::SacPair<IEntitySystemSink*, IEntitySystemSink::SinkFlag> SinkEntry;  // our names
    typedef Gear::SacPair<bool, IEntitySystemSink*> DelayedSink;                       // true: to add

    void StartSinkListIteration();
    void StopSinkListIteration();
    void PrivateSetSink(IEntitySystemSink* sink);
    void PrivateRemoveSink(IEntitySystemSink* sink);
    void InlineRemoveSink(IEntitySystemSink* sink);  // our names
    void ProcessDelayedSinks();
    __forceinline bool HasSink() const { return m_lstSinks.Size() || m_delayedAddLstSinks.Size(); }
    // Calls one of the sinks' functions, for those that have it (our name).
    template <class... Params, class... Args>
    __forceinline void CallSinks(IEntitySystemSink::SinkFlag flag, void (IEntitySystemSink::*function)(Params...), const Args&... args);

    void ProcessRemoveEntityCalls();
    void UnregisterGenericEntity(TEntityHandle<CBaseEntity> entity);
    void CondemnEntity(TEntityHandle<CBaseEntity> entity);
    void Destroy(CBaseEntity* entity);

    struct DeathRowCell {
        CBaseEntity* pEntityInCell;
    };
    struct SRespawnInfo {
        void* m_notifier[2];  // CSmartResourcePtr<CResourceNotifier>
        EntityId m_entityId;
        int m_originalSector;
        uint64 m_layerId[2];  // CLayerId
        bool m_dataIsReady;
        bool m_entityIsDeleted;
    };

    CEntityIDGenerator* m_entityIDGenerator;  // owned
    int m_iteratingThrouhgSinkList;           // how deep; the name is the original's
    ndVector<DelayedSink> m_delayedAddLstSinks;
    ndVector<SinkEntry> m_lstSinks;  // by priority
    EntityMaps m_genericEntities;    // by the entity's own class, then by ID
    ndVector<DeathRowCell> m_deathRow;
    CPooledFactory<CEntityComponent> m_componentFactory;
    CPooledFactory<CBaseEntity> m_entityFactory;
    ndVector<SRespawnInfo> m_entitiesToRespawn;
    CEntitySystemNetwork* m_impNet;
    bool m_spawnAndRemoveMultithreadLock;  // an update or the AI is running: removals wait
    ndList<CEntitySpawnInfo*> m_waitingForArchetypeResEntitiesList;
    ndList<CEntitySpawnInfo*> m_toSpawnEntitiesList;
    ndVector<TEntityHandle<CBaseEntity>> m_entityToRemove;
    ndVector<CEntityComponent*> m_pendingRemoveComponents;

    static __forceinline void CheckLayout() {
        FC4_SIZE(SRespawnInfo, 0x38);
        FC4_OFFSET(CEntitySystem, m_genericEntities, 0x38);
        FC4_OFFSET(CEntitySystem, m_componentFactory, 0x78);
        FC4_OFFSET(CEntitySystem, m_spawnAndRemoveMultithreadLock, 0xC0);
        FC4_OFFSET(CEntitySystem, m_toSpawnEntitiesList, 0xE8);
        FC4_OFFSET(CEntitySystem, m_pendingRemoveComponents, 0x118);
    }
};
FC4_SIZE(CEntitySystem, 0x128);
