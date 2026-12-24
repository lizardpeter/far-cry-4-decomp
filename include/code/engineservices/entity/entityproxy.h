// CEntityProxy: what a handle holds in place of an entity, whether that is loaded or not. All proxies of an ID are in
// one list, found through a map by ID. The counter isn't atomic: handles belong to the engine thread.
#pragma once
#include "code/core/mem/dunianew.h"
#include "code/engineservices/entity/entityid.h"

class CBaseEntity;

class CEntityProxy {
public:
    ~CEntityProxy();

    __forceinline void IncRef() { ++m_refCounter; }
    __forceinline void DecRef() {
        if (--m_refCounter == 0)
            Delete();
    }

    static CEntityProxy* GetEntityProxy(EntityId entityId);  // the ID's first proxy, or a new one without an entity
    static CEntityProxy* GetEntityProxy(CBaseEntity* entity, EntityId entityId);  // a new one; null for a null entity
    static CEntityProxy* GetInvalidProxy();                                       // no ID, no entity, never deleted

    static void OnMarkAsGarbage(EntityId entityId, CBaseEntity* entity);
    static void OnEntityDestroy(EntityId entityId, CBaseEntity* entity);
    static void OnEntityIdChange(EntityId oldId, EntityId newId, CBaseEntity* entity);

    DUNIA_NEW

    EntityId m_entityId;
    uint32 m_refCounter;
    CBaseEntity* m_entity;  // null while it isn't loaded
    CEntityProxy* m_next;   // of the same ID
    bool m_isGarbage;       // m_entity is on its way out

private:
    CEntityProxy(CBaseEntity* entity, EntityId entityId, uint32 refCounter);
    __forceinline CEntityProxy(CBaseEntity* entity, EntityId entityId)
        : m_entityId(entityId), m_refCounter(0), m_entity(entity), m_next(nullptr), m_isGarbage(false) {}

    void Delete();

    typedef ndHashMap<EntityId, CEntityProxy*> ProxyMap;  // our name
    static ProxyMap* GetProxyMap();

    static ProxyMap* m_entityProxyMap;
    static CEntityProxy* ms_invalidProxy;
};
FC4_OFFSET(CEntityProxy, m_entity, 0x10);
FC4_OFFSET(CEntityProxy, m_isGarbage, 0x20);
FC4_SIZE(CEntityProxy, 0x28);

class CSmartEntityProxyPtr {
public:
    __forceinline CSmartEntityProxyPtr(CEntityProxy* proxy) : m_entityProxy(proxy) { proxy->IncRef(); }
    __forceinline CSmartEntityProxyPtr(const CSmartEntityProxyPtr& p) : m_entityProxy(p.m_entityProxy) {
        m_entityProxy->IncRef();
    }
    __forceinline ~CSmartEntityProxyPtr() { m_entityProxy->DecRef(); }
    __forceinline CSmartEntityProxyPtr& operator=(const CSmartEntityProxyPtr& p) {
        p.m_entityProxy->IncRef();
        m_entityProxy->DecRef();
        m_entityProxy = p.m_entityProxy;
        return *this;
    }

    CEntityProxy* m_entityProxy;  // never null
};
FC4_SIZE(CSmartEntityProxyPtr, 8);

#include "code/engineservices/entity/entityhandle.h"
