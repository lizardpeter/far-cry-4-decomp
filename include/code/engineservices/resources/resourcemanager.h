// CResourceManager: finds resources by ID (partial).
#pragma once
#include "code/core/basic/singleton.h"
#include "code/engineservices/resources/resource.h"

class CResourceManager {
    FC4_SINGLETON(CResourceManager)
    CSmartResourcePtr<CResource> GetResource(const CPathID& id, const CStringID& type);  // makes one if need be
    template <class T> CSmartResourcePtr<T> GetResource(const CPathID& id);
    CResource* GetExistingResource(const CPathID& id);
    // GetResource<T>, inlined (our name).
    template <class T> __forceinline CSmartResourcePtr<T> InlineGetResource(const CPathID& id) {
        CResource* resource = GetExistingResource(id);
        if (!resource)
            resource = CreateResource(id, T::GetClassTypeId());
        return CSmartResourcePtr<T>(static_cast<T*>(resource));
    }

private:
    CResource* CreateResource(const CPathID& id, const CStringID& type);
};
