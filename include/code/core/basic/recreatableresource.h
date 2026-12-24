// CRecreatableResource: what can be destroyed with a lost device and made again after it. Nothing asks for that on PC.
#pragma once
#include "fc4.h"

class IResourceRecreator;

class CRecreatableResource {
public:
    __forceinline CRecreatableResource() : m_recreatable(false) {}
    virtual ~CRecreatableResource();
    virtual IResourceRecreator* CreateResourceRecreator() = 0;
    virtual void DestroyResource() = 0;

    bool m_recreatable;  // listed in ms_recreatableResources
};
FC4_SIZE(CRecreatableResource, 0x10);
