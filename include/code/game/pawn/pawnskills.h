// code/game/pawn/pawnskills.h (partial): what a pawn is doing and can do.
#pragma once
#include "code/engine/entity/entity.h"
#include "code/game/pawn/pawnfov.h"

class CPawnSkills {
public:
    // The original's bits have no names we know.
    enum { INTERN_CAMERA_OFFSET_FORCED = 1, INTERN_UNDER_WATER = 8 };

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
    char unk_140[0x1C];
    float m_cameraOffsetBlendTime;
    char unk_160[0xC];
    bool m_doBlendCameraBeautifierOffset;
    char unk_16D[0x10];
    bool m_useIronSight;  // CInterpolatingData<bool>::m_effective
};
FC4_OFFSET(CPawnSkills, m_overrideNearBaseFov, 0x138);
FC4_OFFSET(CPawnSkills, m_cameraOffsetBlendTime, 0x15C);
FC4_OFFSET(CPawnSkills, m_doBlendCameraBeautifierOffset, 0x16C);
FC4_OFFSET(CPawnSkills, m_useIronSight, 0x17D);
