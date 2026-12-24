// code/game/pawn/equipment/equipmentbase.cpp (partial)
#include "code/game/pawn/equipment/equipmentbase.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/pawn/pawn.h"

// 180B3FA10  equipmentbase.cpp:202
float CEquipmentBase::GetBusyDuration() { return 60.0f / CallVirtual<float>(this, 0x138); }  // GetUseRate

// 180B40F80  equipmentbase.cpp:208
void CEquipmentBase::UpdateBusyTime() {
    float now = CTimer::GetInstance()->GetGameTime();
    m_busyUntilTime = CallVirtual<float>(this, 0x1A0) + now;  // GetBusyDuration
}

// 180B4B8F0  equipmentbase.cpp:220
CPawn* CEquipmentBase::GetWielder() const {
    CEntity* entity = m_wielder.GetPtr();
    return entity ? entity->GetComponent<CPawn, 3>() : nullptr;
}

// 180B3FA40  equipmentbase.cpp:284
float CEquipmentBase::GetUseRate() { return 60.0f; }

// 180B410C0  equipmentbase.cpp:327  Half a frame early is close enough.
bool CEquipmentBase::IsReadyToUse(float expectedTime) {
    CTimer* timer = CTimer::GetInstance();
    float left = timer->GetGameTime() - (m_busyUntilTime - expectedTime);
    return left >= timer->GetFrameGameTime() * -0.5f;
}

// 180B4BAC0  equipmentbase.cpp:383
float CEquipmentBase::GetBonusWithWielder(EBonusAttribute type, float value, bool unk) const {
    return GetBonus2(GetWielder(), type, value, unk);
}

// 180B3FA80  equipmentbase.cpp:389
float CEquipmentBase::GetBonusWithWielder(CPawn* wielder, EBonusAttribute type, float value, bool unk) const {
    return GetBonus2(wielder, type, value, unk);
}
