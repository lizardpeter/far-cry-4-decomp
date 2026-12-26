// CFactory: creates objects of a base class by type ID, through functions registered for each type.
#pragma once
#include "code/core/containers/vectormap.h"
#include "code/core/strings/stringid.h"
#include "code/core/thread/critsection.h"

namespace Gear {
template <class A, class B> class SacPair;
}

template <class Base, class Lock> class CFactory {
public:
    DUNIA_NEW

    using Instantiate = Base* (*)(const CStringID& typeID);
    struct SFactoryBucket {
        unsigned int m_size;  // a SacPair in the original. Zero when registered through CDynamicTypeFactory
        unsigned int m_alignment;
        Instantiate m_functionToCall;
    };

    __forceinline CFactory() {}
    virtual ~CFactory() {}
    virtual Base* CreateObject(const CStringID& typeID);  // null for an unknown type

    bool Register(const CStringID& typeID, Instantiate instantiate, bool overwrite,
                  Gear::SacPair<unsigned int, unsigned int> sizeAndAlignment);
    bool UnRegister(const CStringID& typeID);
    __forceinline bool IsRegistered(const CStringID& typeID) {
        m_lock.Lock();
        auto* end = m_creators.End();
        bool found = m_creators.Find(typeID) != end;
        m_lock.Unlock();
        return found;
    }

private:
    ndVectorMap<CStringID, SFactoryBucket> m_creators;
    Lock m_lock;  // held while CreateObject creates
};
