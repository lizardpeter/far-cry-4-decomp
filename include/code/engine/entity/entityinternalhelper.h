// CEntityComponentLookUp: which of an entity's components is of which type. All entities with the same classes of
// components in the same order share one (partial).
#pragma once
#include "code/core/basic/smartptr.h"
#include "code/core/containers/vectormap.h"
#include "code/core/strings/stringid.h"
#include "external/gear/container/pair.h"

class CEntityComponent;
class CEventForwarderDef;

class CEntityComponentLookUp : public CRefCounted {
public:
    CEntityComponent* GetComponent(CStringID type, const ndVector<CEntityComponent*>& components);
    __forceinline CEventForwarderDef& GetEventMap() { return *reinterpret_cast<CEventForwarderDef*>(m_eventMap); }

private:
    void DeleteRefCounted() override;

    Gear::SacPair<CStringID, uint32> m_cache[8];  // the last lookups, before the map: type, index
    uint32 m_cacheIndex;
    ndVector<Pair<CStringID, uint32>> m_lookUp;  // an ndVectorMap in the original
    char m_eventMap[0x40];                       // CEventForwarderDef

    static __forceinline void CheckLayout() { FC4_OFFSET(CEntityComponentLookUp, m_eventMap, 0x68); }
};

class CEntityComponentLookUpManager {
public:
    static CSmartPtr<CEntityComponentLookUp> GetComponentLookUp(const ndVector<CEntityComponent*>& components);
    static void DeleteComponentLookUp(CEntityComponentLookUp* lookUp);
};
