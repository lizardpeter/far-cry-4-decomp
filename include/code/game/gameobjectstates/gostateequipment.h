// CGOStateEquipment (partial): a state that can last as long as the weapon or gadget says.
#pragma once
#include "code/engineservices/gameobjectstatemachine/gostate.h"

class CEquipmentBase;
class CPawn;

class CGOStateEquipment : public CGOState {
private:
    float GetDuration(CEquipmentBase* equipment, CPawn* pawn) const;

public:
    char unk_88[0xCC - 0x88];
    int m_durationPolicy;  // 0: the weapon's cycle
};
FC4_OFFSET(CGOStateEquipment, m_durationPolicy, 0xCC);
