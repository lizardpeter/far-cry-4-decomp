// TEntityHandle: the way to keep hold of an entity. It stays good when the entity is unloaded or deleted, and finds it
// again when an entity with the same ID appears.
#pragma once
#include "code/engineservices/entity/entityproxy.h"
#include "code/engineservices/nomadobject/dynamictype.h"

template <typename T>
class TEntityHandle {
public:
    typedef T Type;  // our name

    __forceinline TEntityHandle() : m_entityProxy(CEntityProxy::GetInvalidProxy()) {}
    __forceinline explicit TEntityHandle(CEntityProxy* proxy) : m_entityProxy(proxy) {}
    __forceinline TEntityHandle(const TEntityHandle& h) : m_entityProxy(h.m_entityProxy) {}
    __forceinline ~TEntityHandle() {}
    __forceinline TEntityHandle& operator=(const TEntityHandle& h) {
        m_entityProxy = h.m_entityProxy;
        return *this;
    }
    // Of another type, without a check.
    template <class U> static __forceinline TEntityHandle StaticCast(const TEntityHandle<U>& h) {  // our name
        return TEntityHandle(h.m_entityProxy.m_entityProxy);
    }

    __forceinline T* GetPtr() const { return static_cast<T*>(m_entityProxy.m_entityProxy->m_entity); }
    __forceinline EntityId GetId() const { return m_entityProxy.m_entityProxy->m_entityId; }
    __forceinline bool IsValid() const { return m_entityProxy.m_entityProxy->m_entity != nullptr; }
    bool IsReady() const;  // loaded, and wants updates

    template <class U> __forceinline bool operator==(const TEntityHandle<U>& h) const {
        const CEntityProxy *a = m_entityProxy.m_entityProxy, *b = h.m_entityProxy.m_entityProxy;
        return a->m_entityId == b->m_entityId && a->m_entity == b->m_entity;
    }
    template <class U> bool operator!=(const TEntityHandle<U>& h) const { return !(*this == h); }  // line 62

    // The invalid handle when the entity isn't loaded or not a T.
    template <class U> static TEntityHandle DynamicCast(const TEntityHandle<U>& h) {  // line 92
        if (T* entity = ::DynamicCast<T>(h.GetPtr()))
            return TEntityHandle(entity->GetHandle().m_entityProxy.m_entityProxy);
        return TEntityHandle();
    }

    CSmartEntityProxyPtr m_entityProxy;
};
