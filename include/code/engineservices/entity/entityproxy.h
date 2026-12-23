// code/engineservices/entity/entityproxy.h (partial): the counted stand-in that handles hold for an entity, loaded or
// not. The counter isn't atomic.
#pragma once
#include "fc4.h"

class CBaseEntity;

class EntityId {
public:
    uint64 m_id;  // all ones for none

    __forceinline EntityId() : m_id(~0ull) {}
    __forceinline bool IsValid() const { return m_id != ~0ull; }
};

class CEntityProxy {
public:
    static CEntityProxy* GetInvalidProxy();
    __forceinline void IncRef() { ++m_refCounter; }
    __forceinline void DecRef() {
        if (--m_refCounter == 0)
            Delete();
    }

    EntityId m_entityId;
    uint32 m_refCounter;
    CBaseEntity* m_entity;

private:
    void Delete();
};
FC4_OFFSET(CEntityProxy, m_entity, 0x10);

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

template <typename T>
class TEntityHandle {
public:
    __forceinline TEntityHandle() : m_entityProxy(CEntityProxy::GetInvalidProxy()) {}
    __forceinline explicit TEntityHandle(CEntityProxy* proxy) : m_entityProxy(proxy) {}
    __forceinline TEntityHandle(const TEntityHandle& h) : m_entityProxy(h.m_entityProxy) {}
    __forceinline ~TEntityHandle() {}

    __forceinline T* GetPtr() const { return reinterpret_cast<T*>(m_entityProxy.m_entityProxy->m_entity); }
    __forceinline EntityId GetId() const { return m_entityProxy.m_entityProxy->m_entityId; }

    CSmartEntityProxyPtr m_entityProxy;
};
