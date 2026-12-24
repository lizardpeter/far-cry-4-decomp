// CPooledFactory: creates and deletes the classes derived from Base, by class ID, each class through a pool of its own.
#pragma once
#include "code/core/containers/vectormap.h"
#include "code/core/strings/stringid.h"

namespace Gear {
class NulLock {
    char m_unused;  // not empty in the original: it moves the vector's members up. Our name
};
}  // namespace Gear

class CPooledFactoryBase {
public:
    typedef ndVectorMap<CStringID, void*, LessThan<CStringID>, Gear::NulLock, ndVector<Pair<CStringID, void*>, Gear::NulLock>>
        Pools;  // our name

    bool Register(const CStringID& typeID, void**& pool, bool overwrite);
    void UnRegister(CStringID typeID);

protected:
    Pools m_pools;
};
FC4_SIZE(CPooledFactoryBase, 0x18);

template <class Base> class CPooledFactory : public CPooledFactoryBase {
public:
    class IPool {  // our name: NoPool, FixedPool and UsedPool derive from it
    public:
        virtual ~IPool();
        virtual void Delete(Base* object) = 0;
        virtual Base* NewObj() = 0;
    };

    Base* CreateObject(const CStringID& typeID);  // null for an unknown class
    // False when the class isn't one of the factory's: the caller then deletes it itself.
    template <class T> bool Delete(T* object);

    // For callers into which the original inlined the two (our names).
    __forceinline Base* InlineCreateObject(const CStringID& typeID) {
        auto* found = m_pools.Find(typeID);
        return found != m_pools.End() ? static_cast<IPool*>(found->second)->NewObj() : nullptr;
    }
    __forceinline bool InlineDelete(Base* object) {
        const Pools& pools = m_pools;
        const auto* found = pools.Find(object->GetObjectTypeId());
        if (found == pools.End())
            return false;
        static_cast<IPool*>(found->second)->Delete(object);
        return true;
    }
};
