// CFactoryNew's type-independent half (partial).
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/strings/stringid.h"
#include "code/core/thread/critsection.h"

struct SFactoryBucket {
    CStringID m_typeID;
    void* m_typeConstructor;
};
FC4_SIZE(SFactoryBucket, 0x10);
using CFactoryBuckets = ndVector<SFactoryBucket, CCritSection>;  // our name
FC4_SIZE(CFactoryBuckets, 0x40);

bool FactoryNewUnregisterSub(CFactoryBuckets* creators, const CStringID& typeID);
bool FactoryNewRegisterSub(CFactoryBuckets* creators, const CStringID& typeID, void* typeConstructor);
