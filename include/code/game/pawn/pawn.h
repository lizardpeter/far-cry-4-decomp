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

    FC4_EXTERN_MEMBER const ndVec_tpl<float, 3> FRONT_DIR;

    // World space, from the skeleton as last animated.
    void GetBodyPartRot(BodyPart part, Gear::Quaternion4<float>& worldRot) const;
    void GetBodyPartPos(BodyPart part, ndVec_tpl<float, 3>& worldPos) const;
    void GetBodyPartModelRot(BodyPart part, Gear::Quaternion4<float>& modelRot) const;
    void GetBodyPartModelPos(BodyPart part, ndVec_tpl<float, 3>& modelPos) const;
    // The camera bone when CPawn::SPawnImpl::Update began: before this frame's animation.
    Gear::Quaternion4<float> GetCachedCameraPartRot() const;
    ndVec_tpl<float, 3> GetCachedCameraPartPos() const;

    char unk_00[0x78];
    float m_aimSpeedModifier;
    float m_walkingSpeedModifier;
    float m_walkingMaxSpeed;
    char unk_84[0xC4 - 0x84];
    float m_sprintingTurnModifier;
    char unk_C8[0x1B0 - 0xC8];
    Gear::Quaternion4<float> m_cachedCameraPartRot;
    ndVec_tpl<float, 3> m_cachedCameraPartPos;
};
FC4_OFFSET(CPawnBody, m_cachedCameraPartRot, 0x1B0);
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

class CGOStateMachineTrack;
class CGOStateMachineDriver {
public:
    void Signal(CStringID signal);
    void Update(float dtFrame);

    char unk_00[0x18];
    CGOStateMachineTrack** m_tracks;  // a vector
    uint32 m_trackCount;
};

class CPawn : public CGameObject, public CBonusPlanOwner {
public:
    void UpdateMovement(const ndVec_tpl<float, 3>& speed, const ndAngle<float>& yaw, bool, bool);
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
