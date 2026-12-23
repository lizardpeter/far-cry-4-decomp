#include "code/core/basic/factorynew.h"

static __forceinline SFactoryBucket* FindBucket(CFactoryBuckets* creators, const CStringID& typeID) {  // our name
    SFactoryBucket* bucket = creators->Begin();
    SFactoryBucket* end = creators->End();
    for (; bucket != end; ++bucket) {
        if (bucket->m_typeID == typeID)
            break;
    }
    return bucket;
}

// 1800093A0  code/core/basic/factorynew.cpp:10
bool FactoryNewUnregisterSub(CFactoryBuckets* creators, const CStringID& typeID) {
    creators->Lock();
    SFactoryBucket* bucket = FindBucket(creators, typeID);
    bool found = bucket != creators->End();
    if (found)
        creators->LessItemsCopy(bucket, 1);
    creators->Unlock();
    return found;
}

// 18000B010  code/core/basic/factorynew.cpp:29
bool FactoryNewRegisterSub(CFactoryBuckets* creators, const CStringID& typeID, void* typeConstructor) {
    SFactoryBucket added = {typeID, typeConstructor};
    creators->Lock();
    bool found = FindBucket(creators, added.m_typeID) != creators->End();
    if (!found)
        *creators->Append(1) = added;
    creators->Unlock();
    return !found;
}
