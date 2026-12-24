#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/core/basic/singleton.h"

class CBaseWorld {
    FC4_SINGLETON(CBaseWorld)
    virtual ~CBaseWorld();
    virtual bool IsSectorInWorkingRegion(int sector) const;

private:
    CSimpleCallback1<void, bool> m_synchCallback;
};
FC4_SIZE(CBaseWorld, 0x18);
