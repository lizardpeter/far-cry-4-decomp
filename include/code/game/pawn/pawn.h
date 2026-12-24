// code/game/pawn/pawn.h (partial), and what the camera needs of its parts
#pragma once
#include "code/engine/entity/entity.h"
#include "code/game/pawn/pawndatacontainer.h"
#include "code/game/pawn/pawnskills.h"
#include "code/game/weapons/weapon.h"

class CPawnBody {
public:
    enum BodyPart { BONE_CAMERA, BONE_HEAD };  // and more

    // World space, from the skeleton as last animated.
    void GetBodyPartRot(BodyPart part, Gear::Quaternion4<float>& worldRot) const;
    void GetBodyPartPos(BodyPart part, ndVec_tpl<float, 3>& worldPos) const;
};

class CInventoryViewPawn {
public:
    CWeapon* GetEquippedWeapon() const;
};

class CGameObject : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
};

class CPawn : public CGameObject {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    CPawnDataContainer& GetDesiredData();
    CPawnDataContainer& GetWritableEffectiveData();
    CPawnSkills& GetSkills();
    CPawnBody& GetBody();
    CInventoryViewPawn* GetInventoryView();
    bool IsFirstPerson() const;
    void SetFirstPerson(bool firstPerson);
    bool AreBinocularsEquipped() const;  // the gadget in the hands, and the game's camera is one
};
