// code/game/pawn/pawnskills.h (partial): what a pawn is doing and can do.
#pragma once
#include "code/engine/entity/entity.h"
#include "code/game/pawn/pawnfov.h"

class CPawnSkills {
public:
    // The original's bits have no names we know.
    enum { INTERN_CAMERA_OFFSET_FORCED = 1, INTERN_UNDER_WATER = 8, INTERN_JUMPS = 0x80 /* our name */, INTERN_SPRINTING = 1 /* of the second byte; our name */ };

    void BlendToFOV_DEPRECATED(CPawnFOV& baseFOV, CPawnFOV& zoomFOV, float currentFOV, float targetFOV, float time, float percent);
    void BlendAndRestoreFOV_DEPRECATED(CPawnFOV& baseFOV, CPawnFOV& zoomFOV, float currentFOV, float time);

    void* vtable;
    unsigned char m_internBool[8];
    char unk_10[8];
    CPawnFOV m_baseFOV;
    CPawnFOV m_nearBaseFOV;
    CPawnFOV m_zoomFOV;
    CPawnFOV m_nearZoomFOV;
    CPawnFOV m_zoomX2FOV;
    CPawnFOV m_nearZoomX2FOV;
    bool m_overrideNearBaseFov;
    float m_nearBaseFovOverride;
    float m_lookSensitivity;
    float m_lookSensitivityHipFire;
    float m_lookSensitivityHipFireMouse;
    float m_lookSensitivityMouse;
    float m_lookSensitivityIronSight;
    float m_lookSensitivityIronSightMouse;
    float m_verticalLookSensitivityIronSight;
    float m_cameraOffsetBlendTime;
    char unk_160[0xC];
    bool m_doBlendCameraBeautifierOffset;
    uint32 m_mentalState;
    float m_angularSpeed;
    float m_verticalAngularSpeed;
    bool m_useIronSightDesired;  // CInterpolatingData<bool> m_useIronSight: m_desired and m_effective
    bool m_useIronSight;
    bool m_useTriggerDesired;  // CInterpolatingData<bool> m_useTrigger
    bool m_useTrigger;
    float m_lookSpeedSpreadOverride;
    float m_coverMoveSpeedMultiplier;
    float m_coverMoveSpeedMultiplierIronSight;
    float m_coverLookSpeedMultiplier;
    float m_coverLookSpeedMultiplierIronSight;
    char unk_194[5];
    bool m_isFlickingWeapon;
    bool m_isInMarksmanMode;
    char unk_19B[5];
    float m_intuitionFactor;
    char unk_1A4[0x1EC - 0x1A4];
    bool m_inventoryWheelOpen;
    bool m_craftingWheelOpen;
    bool m_coopComWheelOpen;
    bool m_isDrivingAndShooting;
};
FC4_OFFSET(CPawnSkills, m_overrideNearBaseFov, 0x138);
FC4_OFFSET(CPawnSkills, m_cameraOffsetBlendTime, 0x15C);
FC4_OFFSET(CPawnSkills, m_doBlendCameraBeautifierOffset, 0x16C);
FC4_OFFSET(CPawnSkills, m_useIronSight, 0x17D);
FC4_OFFSET(CPawnSkills, m_lookSensitivityMouse, 0x14C);
FC4_OFFSET(CPawnSkills, m_lookSpeedSpreadOverride, 0x180);
FC4_OFFSET(CPawnSkills, m_isInMarksmanMode, 0x19A);
FC4_OFFSET(CPawnSkills, m_intuitionFactor, 0x1A0);
FC4_OFFSET(CPawnSkills, m_isDrivingAndShooting, 0x1EF);
