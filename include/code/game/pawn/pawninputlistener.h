// code/game/pawn/pawninputlistener.h (partial): a player's actions made into what their pawn wants.
#pragma once
#include "code/game/gamerprofile/gamerprofile.h"
#include "code/game/pawn/pawn.h"

class CInputAxisValue;
class CPawnInputListener;

namespace Gear {
template <typename F>
class Vector2;
template <>
class Vector2<float> {
public:
    float x, y;

private:
    FC4_EXTERN_MEMBER const Vector2 ZERO;
    friend class ::CPawnInputListener;
};
}  // namespace Gear

class CMountedWeapon;

class ITerminalInputListener {
public:
    struct SContext {
        void* unk_0;
        bool unk_8;  // the listener gets actions
    };
};

class CPawnInputListener : public ITerminalInputListener {
public:
    virtual void UpdateTerminalListener(SContext& context, bool preInputDriverUpdate);

private:
    void ResetInputs();
    void UpdateLook(float deltaTime);
    void FollowEnemy(float deltaTime, ndAngle3<float>& angles);
    void AimAssist(CInputAxisValue& axisValue, SContext& context, bool isMouseInput);
    void InitAimAssistSettings();
    void ApplyAimingHelpers(CWeapon* weapon, float deltaTime, float& x, float& y, bool isMouseInput);
    void GetWeaponLookSensitivity(float& xSensitivityOUT, float& ySensitivityOUT, bool isMouseInput);
    bool InIronsightTransition();
    void TestFocusFireFlickInputs(float unk1, float unk2, float x, float y, float length, SContext& context);
    bool FindFocusFireFlickAimTarget(bool unk);
    void ProcessLook(const CInputAxisValue& axisValue, SContext& context);
    void ProcessLookPOV(const CInputAxisValue& axisValue);
    void ApplyAimingAccelDecel(float& x, float& y, float accelX, float accelY, float maxChangeX, float maxChangeY,
                               float deltaTime);
    void UpdateCameraOffset(float deltaTime);
    void UpdateDelayedJump(float deltaTime);
    void ProcessJump();
    bool UpdateVehicle();
    void UpdateSpeed(float deltaTime);
    void UpdateReviveSpam();

public:
    char unk_8[0x21 - 0x8];
    bool m_enableAcceleration;
    char unk_22[0x34 - 0x22];
    float m_ironsightHelperStart;  // our name, as the next: shares of the way into the sights
    float m_ironsightHelperEnd;
    char unk_3C[4];
    float m_focusFireFlickDirection[3];  // our name
    bool m_focusFireFlickPressed;
    bool m_focusFireApplyFlickAim;
    char unk_4E[0x90 - 0x4E];
    TEntityHandle<CEntity> m_focusFireTarget;
    char unk_98[0xAC - 0x98];
    float m_LastUpDown;
    float m_LastLeftRight;
    float m_LastLookXAccelerated;
    float m_LastLookYAccelerated;
    char unk_BC[0xE5 - 0xBC];
    bool m_movementInputReceived;
    bool m_lookInputReceived;
    bool m_lookLocked;
    bool m_LookIsMouseInput;
    bool m_blockLookLeft;
    bool m_blockLookRight;
    bool m_blockLookUpDown;
    bool m_followEnemy;
    char unk_ED[0xFC - 0xED];
    float m_moveUpDown;  // our names
    float m_moveLeftRight;
    float m_lookUpDown;
    float m_lookLeftRight;
    bool m_sprintLocked;
    float m_sprintTime;
    float m_deployWingsuitTime;
    bool m_bCanDeployWingsuit;
    char unk_119[0x124 - 0x119];
    Gear::Vector2<float> m_lookPOV;
    bool m_lookPOVEnabled;
    char unk_12D[0x140 - 0x12D];
    float m_lastEnemyPosition[3];
    char unk_14C[0x158 - 0x14C];
    bool m_sprintToggled;  // our names: asked for by a press, or for as long as a key is held
    bool m_sprintHeld;
    char unk_15A[0x178 - 0x15A];
    TEntityHandle<CEntity> m_lastEnemyEntity;
    char unk_180[8];
    CPawn* m_pawn;
    CProfileSpecificGameConfig* m_gamerProfileConfig;
    char unk_198[0x1AC - 0x198];
    bool m_wasCraftingOpen;
};
FC4_OFFSET(CPawnInputListener, m_enableAcceleration, 0x21);
FC4_OFFSET(CPawnInputListener, m_focusFireFlickPressed, 0x4C);
FC4_OFFSET(CPawnInputListener, m_focusFireTarget, 0x90);
FC4_OFFSET(CPawnInputListener, m_LookIsMouseInput, 0xE8);
FC4_OFFSET(CPawnInputListener, m_followEnemy, 0xEC);
FC4_OFFSET(CPawnInputListener, m_moveUpDown, 0xFC);
FC4_OFFSET(CPawnInputListener, m_lookUpDown, 0x104);
FC4_OFFSET(CPawnInputListener, m_sprintTime, 0x110);
FC4_OFFSET(CPawnInputListener, m_lookPOVEnabled, 0x12C);
FC4_OFFSET(CPawnInputListener, m_sprintToggled, 0x158);
FC4_OFFSET(CPawnInputListener, m_lastEnemyEntity, 0x178);
FC4_OFFSET(CPawnInputListener, m_pawn, 0x188);
FC4_OFFSET(CPawnInputListener, m_gamerProfileConfig, 0x190);
FC4_OFFSET(CPawnInputListener, m_wasCraftingOpen, 0x1AC);
