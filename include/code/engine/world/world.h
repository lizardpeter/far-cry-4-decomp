// CWorld: the map's sectors and which entities are in them (partial).
#pragma once
#include "code/core/math/vector.h"
#include "code/engineservices/entity/entityproxy.h"
#include "code/engineservices/world/baseworld.h"

class CEntity;

// code/engine/world/metasectorhelper.h
class CMetaSectorHelper {
public:
    int GetMetaSectorId(const TEntityHandle<CEntity>& entity);  // -1 for none
};

class CWorld : public CBaseWorld {
public:
    static __forceinline CWorld* GetInstance() { return static_cast<CWorld*>(ms_instance); }
    static __forceinline const ndVec_tpl<float, 3>& GetInvalidPos() { return ms_invalidPos; }

    int GetSectorIdFromPos(const ndVec_tpl<float, 3>& pos, bool clamp) const;
    void UpdateEntitySector(TEntityHandle<CEntity> entity, bool force);
    void RemoveEntity(const TEntityHandle<CEntity>& entity);
    void OnAlwaysLoadedChange(TEntityHandle<CEntity> entity);
    __forceinline CMetaSectorHelper* GetMetaSectorHelper() const { return m_metaSectorHelper; }

private:
    FC4_EXTERN_MEMBER ndVec_tpl<float, 3> ms_invalidPos;

    char unk_018[0x198 - 0x18];
    CMetaSectorHelper* m_metaSectorHelper;  // our name

    static __forceinline void CheckLayout() { FC4_OFFSET(CWorld, m_metaSectorHelper, 0x198); }
};
