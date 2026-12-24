// The physics' ray casts (partial).
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/math/vector.h"
#include "code/engine/entity/entity.h"

class CPhysEntity;
class CPhysWorldImpl;

struct SPhysRayHit {
    ndVec_tpl<float, 3> point;
    ndVec_tpl<float, 3> normal;
    char unk_18[0x20];
};

class CPhysCollisionFilter {
public:
    CPhysCollisionFilter(unsigned int layerMask, uint32 systemGroup);
    virtual ~CPhysCollisionFilter();

    uint32 m_layerMask;
    uint32 m_systemGroup;
};

class CPhysComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    const ndVector<CPhysEntity*>& GetPhysEntities() const;
};

class CPhysWorld {
public:
    static __forceinline CPhysWorld* GetInstance() { return ms_instance; }
    // From pos to pos + dir. skipped may be null.
    void RayCast(const ndVec_tpl<float, 3>& pos, const ndVec_tpl<float, 3>& dir, ndVector<SPhysRayHit>& hits,
                 const CPhysCollisionFilter& filter, const ndVector<CPhysEntity*>* skipped, uint32 flags);
    float GetTotalPhysDeltaTime() const;
    float GetTimeStepRest() const;
    float GetFixedStepTime() const;

protected:
    FC4_EXTERN_MEMBER CPhysWorld* ms_instance;

private:
    char unk_00[0xC0];
    CPhysWorldImpl* m_impl;
};
