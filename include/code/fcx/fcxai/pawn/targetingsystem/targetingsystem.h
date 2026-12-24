// CTargetingSystem: whom an AI pawn attacks. Only what Update needs.
#pragma once
#include "code/core/basic/singleton.h"
#include "code/engine/entity/entity.h"

class CPawnAgentPart {  // a base of CPawnAgent; our name
public:
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    FC4_TEN_VIRTUALS(unk_2)
    virtual void unk_30();
    virtual void unk_31();
    virtual void unk_32();
    virtual void unk_33();
    virtual const TEntityHandle<CEntity>& GetTarget() const;  // slot 34; our name
};
class CPawnAgent {
public:
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    FC4_TEN_VIRTUALS(unk_2)
    FC4_TEN_VIRTUALS(unk_3)
    FC4_TEN_VIRTUALS(unk_4)
    virtual void unk_50();
    virtual void unk_51();
    virtual void unk_52();
    virtual void unk_53();
    virtual bool IsTargetingOff() const;  // slot 54; our name

    __forceinline const CPawnAgentPart* GetPart() const { return reinterpret_cast<const CPawnAgentPart*>(m_part); }

private:
    friend struct CPawnAgentLayout;
    unsigned char unk_008[0x1B8];
    unsigned char m_part[8];  // a CPawnAgentPart
};
struct CPawnAgentLayout {
    FC4_OFFSET(CPawnAgent, m_part, 0x1C0);
};

class CTargetingSystem {
public:
    virtual void unk_00();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void UpdateInternal(float deltaTime);
    void Update();

private:
    friend struct CTargetingSystemLayout;
    CPawnAgent* m_owner;
    float m_lastUpdate;  // game time; negative before the first
    float m_updatePeriod;
    bool m_forceUpdate;
};
struct CTargetingSystemLayout {
    FC4_OFFSET(CTargetingSystem, m_forceUpdate, 0x18);
};
