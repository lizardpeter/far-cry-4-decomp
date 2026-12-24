// code/game/pawn/pawn.h (partial), and what the camera needs of its parts
#pragma once
#include "code/engine/entity/entity.h"
#include "code/game/pawn/pawndatacontainer.h"
#include "code/game/pawn/pawnskills.h"
#include "code/game/weapons/weapon.h"

class CTerminal;
class CPawnInputListener;
class CProceduralSway;

class CPawnBody {
public:
    enum BodyPart { BONE_CAMERA, BONE_HEAD };  // and more

    // World space, from the skeleton as last animated.
    void GetBodyPartRot(BodyPart part, Gear::Quaternion4<float>& worldRot) const;
    void GetBodyPartPos(BodyPart part, ndVec_tpl<float, 3>& worldPos) const;

    char unk_00[0x78];
    float m_aimSpeedModifier;
    float m_walkingSpeedModifier;
    float m_walkingMaxSpeed;
    char unk_84[0xC4 - 0x84];
    float m_sprintingTurnModifier;
};
FC4_OFFSET(CPawnBody, m_sprintingTurnModifier, 0xC4);

// code/game/pawn/gadgets/gadget.h
class CGadgetPropertiesCommon {
public:
    __forceinline const CNoCaseStringID& GetCategory() const { return m_categoryList[m_category]; }  // our name

    char unk_00[0x3C];
    int m_category;

private:
    static __declspec(dllimport) CNoCaseStringID m_categoryList[];
};
class CGadget {
public:
    CGadgetPropertiesCommon* GetProperties();
};

enum ESpecialAmmoType { ESpecialAmmoType_All = 8 };

class CInventoryViewPawn {
public:
    CWeapon* GetEquippedWeapon() const;
    CGadget* GetEquippedGadget() const;
    bool HasUnlimitedAmmo() const;
    int GetAmmo(const CNoCaseStringID& ammoType, ESpecialAmmoType specialType);
};

class CGameObject : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
};

class CGOStateMachineDriver {
public:
    void Signal(CStringID signal);
};

class CPawn : public CGameObject, public CBonusPlanOwner {
public:
    __forceinline CGOStateMachineDriver* GetStateMachineDriver() {  // our name
        return CallVirtual<CGOStateMachineDriver*>(this, 0x100);
    }
    static const SHierarchyInfo* GetClassHierarchyInfo();

    CPawnDataContainer& GetDesiredData();
    const CPawnDataContainer& GetEffectiveData() const;
    CPawnDataContainer& GetWritableEffectiveData();
    CPawnSkills& GetSkills();
    CPawnBody& GetBody();
    CInventoryViewPawn* GetInventoryView();
    bool IsFirstPerson() const;
    void SetFirstPerson(bool firstPerson);
    bool AreBinocularsEquipped() const;  // the gadget in the hands, and the game's camera is one
    bool IsBehindCover() const;
    bool HasClearedCover() const;
    bool IsAI() const;
    bool IsInAir() const;
    bool IsFallingAndLandingEnabled() const;
    bool IsPerformingJump() const;
    void TryAbortHealing();
    float GetDistanceToGround() const;
    float GetDistanceToImpact() const;
    CPawnInputListener& GetInputListener();
    CProceduralSway& GetProceduralSway();

    char unk_50[0x8E - 0x50];
    bool m_ghostActive;
    char unk_8F[0xC0 - 0x8F];
    CTerminal* m_attachedTerminal;
};
FC4_OFFSET(CPawn, m_attachedTerminal, 0xC0);
