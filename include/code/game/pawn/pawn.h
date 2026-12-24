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
    char unk_7C[0xC4 - 0x7C];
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

class CInventoryViewPawn {
public:
    CWeapon* GetEquippedWeapon() const;
    CGadget* GetEquippedGadget() const;
};

class CGameObject : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
};

class CGOStateMachineDriver {
public:
    void Signal(CStringID signal);
};

class CPawn : public CGameObject {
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
    float GetDistanceToGround() const;
    float GetDistanceToImpact() const;
    CPawnInputListener& GetInputListener();
    CProceduralSway& GetProceduralSway();

    char unk_18[0xC0 - 0x18];
    CTerminal* m_attachedTerminal;
};
