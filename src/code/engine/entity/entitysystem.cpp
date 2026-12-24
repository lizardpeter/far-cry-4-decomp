// Not here yet: Init, the spawning from archetypes and ProcessEntitiesToSpawn/ToRespawn, which need the archetype library
// and the sectors, and the searches by radius and frustum, which need the physics world.
#include "code/engine/entity/entitysystem.h"
#include "code/engine/entity/entityupdatemanager.h"
#include "code/engineservices/engineservices.h"
#include "code/engineservices/resources/resourcecontainer.h"
#include "code/engineservices/timer/budgettimer.h"

// 180723C20  code/engine/entity/entitysystem.cpp:668
void CEntitySystem::CleanUp() {
    for (GenericEntityMapIterator<TEntityHandle<CBaseEntity>> i(m_genericEntities); !i.IsEnd(); ++i)
        RemoveGenericEntity(*i);
}

// 18070B2D0  code/engine/entity/entitysystem.cpp:680
void CEntitySystem::SetSink(IEntitySystemSink* sink) {
    if (!sink)
        return;
    for (SinkEntry *i = m_lstSinks.Begin(), *end = m_lstSinks.End(); i != end; ++i) {
        if (i->first == sink)
            return;
    }
    m_delayedAddLstSinks.InlinePushBack(DelayedSink(true, sink));
}

// 1807073C0  code/engine/entity/entitysystem.cpp:711
void CEntitySystem::PrivateSetSink(IEntitySystemSink* sink) {
    const IEntitySystemSink::SinkFlag flags = sink->ComputeFlag();
    SinkEntry* i = m_lstSinks.Begin();
    SinkEntry* end = m_lstSinks.End();
    for (; i != end; ++i) {
        if (i->first->GetPriority() > sink->GetPriority()) {
            m_lstSinks.Insert(i, SinkEntry(sink, flags));
            break;
        }
    }
    if (i == end)
        m_lstSinks.InlinePushBack(SinkEntry(sink, flags));
}

// 18070B330  code/engine/entity/entitysystem.cpp:734
void CEntitySystem::RemoveSink(IEntitySystemSink* sink) {
    // Only the first request for it is dropped, whether that was to add or to remove it.
    for (DelayedSink *i = m_delayedAddLstSinks.Begin(), *end = m_delayedAddLstSinks.End(); i != end; ++i) {
        if (i->second == sink) {
            m_delayedAddLstSinks.LessItemsNative(i, 1);
            return;
        }
    }
    if (m_iteratingThrouhgSinkList != 0)
        m_delayedAddLstSinks.InlinePushBack(DelayedSink(false, sink));
    else
        InlineRemoveSink(sink);
}

// Inlined in StopSinkListIteration and RemoveSink; the original also has it as PrivateRemoveSink.
__forceinline void CEntitySystem::InlineRemoveSink(IEntitySystemSink* sink) {
    for (SinkEntry *i = m_lstSinks.Begin(), *end = m_lstSinks.End(); i != end; ++i) {
        if (i->first == sink) {
            m_lstSinks.LessItemsNative(i, 1);
            return;
        }
    }
}

// 180704660  code/engine/entity/entitysystem.cpp  Its line isn't known.
void CEntitySystem::PrivateRemoveSink(IEntitySystemSink* sink) { InlineRemoveSink(sink); }

__forceinline void CEntitySystem::ProcessDelayedSinks() {
    for (DelayedSink *i = m_delayedAddLstSinks.Begin(), *end = m_delayedAddLstSinks.End(); i != end; ++i) {
        if (i->first)
            PrivateSetSink(i->second);
        else
            PrivateRemoveSink(i->second);
    }
    m_delayedAddLstSinks.ClearAndFree();
}

// 180707510  code/engine/entity/entitysystem.cpp:756
void CEntitySystem::StartSinkListIteration() {
    if (m_iteratingThrouhgSinkList == 0)
        ProcessDelayedSinks();
    ++m_iteratingThrouhgSinkList;
}

// 180707590  code/engine/entity/entitysystem.cpp  Its line isn't known.
void CEntitySystem::StopSinkListIteration() {
    if (--m_iteratingThrouhgSinkList == 0)
        ProcessDelayedSinks();
}

template <class... Params, class... Args>
__forceinline void CEntitySystem::CallSinks(IEntitySystemSink::SinkFlag flag, void (IEntitySystemSink::*function)(Params...),
                                            const Args&... args) {
    StartSinkListIteration();
    for (SinkEntry *i = m_lstSinks.Begin(), *end = m_lstSinks.End(); i != end; ++i) {
        if (i->second & flag)
            (i->first->*function)(args...);
    }
    StopSinkListIteration();
}

// 180721740  code/engine/entity/entitysystem.cpp:815
TEntityHandle<CBaseEntity> CEntitySystem::SpawnGenericEntity(const CStringID& type, EntityId id) {
    if (!id.IsValid())
        id = m_entityIDGenerator->GetNewId();
    CBaseEntity* entity = m_entityFactory.InlineCreateObject(type);
    if (!entity)
        return TEntityHandle<CBaseEntity>();
    entity->SetId(id);
    TEntityHandle<CBaseEntity> handle = entity->GetHandle();
    m_genericEntities[type][id] = handle;
    if (HasSink()) {
        TEntityHandle<CEntity> spawned = TEntityHandle<CEntity>::StaticCast(handle);
        if (spawned.IsValid())
            CallSinks(IEntitySystemSink::eSink_Spawn, &IEntitySystemSink::OnSpawn, spawned);
    }
    return handle;
}

// 180721B60  code/engine/entity/entitysystem.cpp:1405
bool CEntitySystem::ChangeGenericEntityID(TEntityHandle<CBaseEntity> entity, EntityId newId) {
    const EntityId oldId = entity.GetPtr()->GetId();
    if (oldId == newId)
        return false;
    EntityMap& entities = m_genericEntities[entity.GetPtr()->GetObjectTypeId()];
    entities.Erase(oldId);
    entities[newId] = entity;
    entity.GetPtr()->ChangeId(newId);
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_ChangeId, &IEntitySystemSink::OnChangeId, oldId, newId);
    return true;
}

// 18070B6D0  code/engine/entity/entitysystem.cpp:1447
TEntityHandle<CBaseEntity> CEntitySystem::GetGenericEntity(const CStringID& type, EntityId id) {
    if (!id.IsValid())
        return TEntityHandle<CBaseEntity>();
    EntityMaps::Iterator own = m_genericEntities.Find(type);
    if (own != m_genericEntities.End()) {
        EntityMap::Iterator found = own->second.Find(id);
        if (found)
            return found->second;
    }
    for (EntityMaps::Iterator map = m_genericEntities.Begin(); map != m_genericEntities.End(); ++map) {
        // All in a map are of one class: any that is loaded tells whether it derives from the type.
        for (EntityMap::Iterator i = map->second.Begin(); i; ++i) {
            if (const CBaseEntity* entity = i->second.GetPtr()) {
                if (entity->GetHierarchyInfo()->IsAKindOf(type)) {
                    EntityMap::Iterator found = map->second.Find(id);
                    if (found)
                        return found->second;
                }
                break;
            }
        }
    }
    return TEntityHandle<CBaseEntity>();
}

// 180722D70  code/engine/entity/entitysystem.cpp:1460
void CEntitySystem::RemoveGenericEntity(TEntityHandle<CBaseEntity> entity) {
    const EntityId id = entity.GetId();
    if (!entity.IsValid()) {
        RemoveEntityFromPendingSpawnLists(id);
    } else if (m_spawnAndRemoveMultithreadLock) {
        m_entityToRemove.InlinePushBack(entity);
    } else {
        TEntityHandle<CBaseEntity> found = m_genericEntities[entity.GetPtr()->GetObjectTypeId()][id];
        if (found.IsValid()) {
            TEntityHandle<CEntity> withComponents = TEntityHandle<CEntity>::DynamicCast(found);
            if (!withComponents.IsValid() || !withComponents.GetPtr()->IsGarbage()) {
                UnregisterGenericEntity(found);
                CondemnEntity(found);
            }
        }
    }
}

// 180722F10  code/engine/entity/entitysystem.cpp:1499
void CEntitySystem::RemoveGenericEntity(EntityId id) {
    for (EntityMaps::Iterator map = m_genericEntities.Begin(); map != m_genericEntities.End(); ++map) {
        EntityMap::Iterator found = map->second.Find(id);
        if (found && found->second.IsValid()) {
            RemoveGenericEntity(found->second);
            return;
        }
    }
    RemoveEntityFromPendingSpawnLists(id);
}

// 180700B80  code/engine/entity/entitysystem.cpp:1544
bool CEntitySystem::IsEntityPendingSpawn(EntityId id) const {
    for (ndList<CEntitySpawnInfo*>::Iterator i = m_waitingForArchetypeResEntitiesList.Begin();
         i != m_waitingForArchetypeResEntitiesList.End(); ++i) {
        if ((*i)->m_entityId == id)
            return true;
    }
    for (ndList<CEntitySpawnInfo*>::Iterator i = m_toSpawnEntitiesList.Begin(); i != m_toSpawnEntitiesList.End(); ++i) {
        if ((*i)->m_entityId == id)
            return true;
    }
    return false;
}

// 180721CA0  code/engine/entity/entitysystem.cpp:1642
void CEntitySystem::UnregisterGenericEntity(TEntityHandle<CBaseEntity> entity) {
    const CStringID type = entity.GetPtr()->GetObjectTypeId();
    const EntityId id = entity.GetPtr()->GetId();
    TEntityHandle<CEntity> withComponents = TEntityHandle<CEntity>::DynamicCast(entity);
    if (withComponents.IsValid()) {
        // One lock for being always loaded, and one for being loaded.
        if (withComponents.GetPtr()->IsAlwaysLoaded() && withComponents.GetPtr()->GetEntityRes()->GetLockDataCount() != 0)
            withComponents.GetPtr()->GetEntityRes()->UnlockResourceData();
        if (withComponents.GetPtr()->GetEntityRes()->GetLockDataCount() != 0)
            withComponents.GetPtr()->GetEntityRes()->UnlockResourceData();
    }
    CEntityProxy::OnMarkAsGarbage(id, withComponents.GetPtr());  // for an entity of another class: null, so none is marked
    if (withComponents.IsValid())
        withComponents.GetPtr()->MarkAsGarbage();
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_Remove, &IEntitySystemSink::OnRemove, entity);
    if (withComponents.IsValid()) {
        TEntityHandle<CEntity> removed = withComponents;
        if (CBindingComponent* binding = removed.GetPtr()->m_bindingComponent)
            binding->RemoveEntityBindings();
        const CEntity::CInternalBool& state = removed.GetPtr()->m_internBool;
        if (state.m_isBeingSerialized || state.m_isBeingInitialized || state.m_isBeingFinalizedOnFiber)
            CBudgetTimer::GetInstance()->ForceFiberCompletion(false);
        removed.GetPtr()->ShutDown();
    }
    m_genericEntities[type][id] = TEntityHandle<CBaseEntity>();  // the entry goes when the entity is destroyed
}

// 18070B960  code/engine/entity/entitysystem.cpp:1738
void CEntitySystem::CondemnEntity(TEntityHandle<CBaseEntity> entity) { m_deathRow.Add(DeathRowCell{entity.GetPtr()}); }

// 180723F20  code/engine/entity/entitysystem.cpp:1857
void CEntitySystem::Update(float deltaTime, EEntityUpdateStep step) {
    const bool locked = m_spawnAndRemoveMultithreadLock;
    m_spawnAndRemoveMultithreadLock = true;
    CEntityUpdateManager* updater = CEntityUpdateManager::GetInstance();
    updater->Update(deltaTime, step);
    updater->GetSync().WaitTasksDone(Gear::Shears::LTSync::kWaitForAll, 0,
                                     CEngineServices::GetInstance()->GetWaitOnFiberMode());
    m_spawnAndRemoveMultithreadLock = locked;
    ProcessRemoveEntityCalls();
    ProcessEntitiesToRespawn();
}

// 180723230  code/engine/entity/entitysystem.cpp:1908
void CEntitySystem::ProcessRemoveEntityCalls() {
    for (TEntityHandle<CBaseEntity> *i = m_entityToRemove.Begin(), *end = m_entityToRemove.End(); i != end; ++i)
        RemoveGenericEntity(*i);
    if (m_entityToRemove.Size() != 0)
        m_entityToRemove.LessItemsCopy(m_entityToRemove.Begin(), m_entityToRemove.Size());
}

// 180721FB0  code/engine/entity/entitysystem.cpp:1918
void CEntitySystem::Destroy(CBaseEntity* entity) {
    const CStringID type = entity->GetObjectTypeId();
    EntityMap::Iterator found = m_genericEntities[type].Find(entity->GetId());
    // Another entity may have taken the ID in the meantime.
    if (found != m_genericEntities[type].End() && !found->second.IsValid())
        m_genericEntities[type].Erase(found);
    if (CEntity* withComponents = DynamicCast<CEntity>(entity))
        withComponents->Destroy();
    m_entityFactory.InlineDelete(entity);
}

// 180722180  code/engine/entity/entitysystem.cpp:1973
void CEntitySystem::DestroyCondemnedEntities(bool all) {
    CBudgetTimer::Scope scope;
    if (m_deathRow.Size() != 0) {
        const uint32 tenth = m_deathRow.Size() / 10;
        const uint32 least = tenth > 20 ? 20 : tenth;  // even when there is no time
        uint32 count = 0;
        do {
            if (!all && CBudgetTimer::GetInstance()->IsElapsed() && count >= least)
                break;
            Destroy(m_deathRow[count].pEntityInCell);
        } while (++count != m_deathRow.Size());
        m_deathRow.LessItemsNative(m_deathRow.Begin(), count);
    }
    if (m_deathRow.Size() == 0) {
        for (SRespawnInfo *i = m_entitiesToRespawn.Begin(), *end = m_entitiesToRespawn.End(); i != end; ++i)
            i->m_entityIsDeleted = true;
    }
}

// 1807047E0  code/engine/entity/entitysystem.cpp:2009
bool CEntitySystem::IsIDUsed(EntityId id) {
    for (EntityMaps::Iterator map = m_genericEntities.Begin(); map != m_genericEntities.End(); ++map) {
        EntityMap::Iterator found = map->second.Find(id);
        if (found && found->second.IsValid())
            return true;
    }
    return false;
}

// 180707600  code/engine/entity/entitysystem.cpp:2042
void CEntitySystem::OnEntityInitialize(TEntityHandle<CEntity> entity) {
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_Initialize, &IEntitySystemSink::OnInitialize, entity);
}

// 180707780  code/engine/entity/entitysystem.cpp:2060
void CEntitySystem::OnEntityFinalize(TEntityHandle<CEntity> entity) {
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_Finalize, &IEntitySystemSink::OnFinalize, entity);
}

// 180707900  code/engine/entity/entitysystem.cpp:2078
void CEntitySystem::OnEntityReady(TEntityHandle<CEntity> entity) {
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_Ready, &IEntitySystemSink::OnReady, entity);
}

// 180707A80  code/engine/entity/entitysystem.cpp:2096
void CEntitySystem::OnEntityUnload(TEntityHandle<CEntity> entity) {
    if (HasSink())
        CallSinks(IEntitySystemSink::eSink_Unload, &IEntitySystemSink::OnUnload, entity);
}

// 1807120A0  code/engine/entity/entitysystem.cpp:2390
void CEntitySystem::NotifyUpdaterCompletion() {
    for (uint32 i = 0; i < m_pendingRemoveComponents.Size(); i++) {
        CEntityComponent* component = m_pendingRemoveComponents[i];
        if (!m_componentFactory.InlineDelete(component))
            delete component;
    }
    m_pendingRemoveComponents.ClearAndFree();
}
