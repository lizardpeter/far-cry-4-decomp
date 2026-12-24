#include "code/engineservices/entity/entityproxy.h"

CEntityProxy::ProxyMap* CEntityProxy::m_entityProxyMap = nullptr;
CEntityProxy* CEntityProxy::ms_invalidProxy = nullptr;

// Inlined everywhere; its line isn't known.
__forceinline CEntityProxy::ProxyMap* CEntityProxy::GetProxyMap() {
    if (!m_entityProxyMap)
        m_entityProxyMap = new (CMemMng::NMalloc(sizeof(ProxyMap), 0)) ProxyMap(512);
    return m_entityProxyMap;
}

// 18008E680  code/engineservices/entity/entityproxy.cpp:18
CEntityProxy::CEntityProxy(CBaseEntity* entity, EntityId entityId, uint32 refCounter)
    : m_entityId(entityId), m_refCounter(refCounter), m_entity(entity), m_next(nullptr), m_isGarbage(false) {
    (*GetProxyMap())[entityId] = this;
}

// 18008ACA0  code/engineservices/entity/entityproxy.cpp:64
CEntityProxy::~CEntityProxy() {
    ProxyMap::Iterator found = GetProxyMap()->Find(m_entityId);
    if (!found)
        return;
    CEntityProxy* previous = nullptr;
    CEntityProxy* proxy = found->second;
    while (proxy && proxy != this) {
        previous = proxy;
        proxy = proxy->m_next;
    }
    // One that isn't in the list would be read through null here, in the original too.
    if (previous)
        previous->m_next = proxy->m_next;
    else
        found->second = proxy->m_next;
    if (!found->second)
        GetProxyMap()->Erase(m_entityId);
}

// 18008E6F0  code/engineservices/entity/entityproxy.cpp:98
void CEntityProxy::Delete() { delete this; }

// 18008E720  code/engineservices/entity/entityproxy.cpp:103
CEntityProxy* CEntityProxy::GetEntityProxy(EntityId entityId) {
    CEntityProxy*& first = (*GetProxyMap())[entityId];
    if (!first)
        first = new CEntityProxy(nullptr, entityId);
    return first;
}

// 18008E7B0  code/engineservices/entity/entityproxy.cpp:115
CEntityProxy* CEntityProxy::GetEntityProxy(CBaseEntity* entity, EntityId entityId) {
    if (!entity)
        return nullptr;
    CEntityProxy*& first = (*GetProxyMap())[entityId];
    if (!first) {
        first = new CEntityProxy(entity, entityId);
    } else {
        CEntityProxy* proxy = new CEntityProxy(entity, entityId);
        proxy->m_next = first;
        first = proxy;
    }
    // Handles made before the entity existed find it now.
    for (CEntityProxy* proxy = first; proxy; proxy = proxy->m_next)
        proxy->m_entity = proxy->m_entity ? proxy->m_entity : entity;
    return first;
}

// 18008ADE0  code/engineservices/entity/entityproxy.cpp:156
void CEntityProxy::OnEntityDestroy(EntityId entityId, CBaseEntity* entity) {
    if (!entityId.IsValid())
        return;
    CEntityProxy* first = GetProxyMap()->Find(entityId)->second;
    // Its handles move on to another entity with the same ID, if there is one.
    CBaseEntity* other = nullptr;
    for (CEntityProxy* proxy = first; proxy; proxy = proxy->m_next) {
        if (proxy->m_entity && proxy->m_entity != entity) {
            other = proxy->m_entity;
            break;
        }
    }
    for (CEntityProxy* proxy = first; proxy; proxy = proxy->m_next)
        proxy->m_entity = proxy->m_entity == entity ? other : proxy->m_entity;
}

// 18008AEF0  code/engineservices/entity/entityproxy.cpp:192
void CEntityProxy::OnMarkAsGarbage(EntityId entityId, CBaseEntity* entity) {
    if (!entityId.IsValid())
        return;
    for (CEntityProxy* proxy = GetProxyMap()->Find(entityId)->second; proxy; proxy = proxy->m_next) {
        if (proxy->m_entity == entity)
            proxy->m_isGarbage = true;
    }
}

// 18008E8A0  code/engineservices/entity/entityproxy.cpp:215
void CEntityProxy::OnEntityIdChange(EntityId oldId, EntityId newId, CBaseEntity* entity) {
    CEntityProxy* moved = nullptr;
    ProxyMap* map = GetProxyMap();
    ProxyMap::Iterator old = map->Find(oldId);
    if (old) {
        moved = old->second;
        map->Erase(old);
    }
    for (CEntityProxy* proxy = moved; proxy; proxy = proxy->m_next)
        proxy->m_entityId = newId;
    ProxyMap::Iterator found = GetProxyMap()->Find(newId);
    if (found) {
        // Only the first of the moved proxies joins the list; the others are lost to the map. Null when there were none.
        moved->m_next = found->second;
        found->second = moved;
    } else {
        (*GetProxyMap())[newId] = moved;
    }
    for (CEntityProxy* proxy = moved; proxy; proxy = proxy->m_next)
        proxy->m_entity = proxy->m_entity ? proxy->m_entity : entity;
}

// 18008EB20  code/engineservices/entity/entityproxy.cpp:264
CEntityProxy* CEntityProxy::GetInvalidProxy() {
    if (!ms_invalidProxy)
        ms_invalidProxy = new CEntityProxy(nullptr, EntityId(), 1);
    return ms_invalidProxy;
}
