// code/game/camera/camerashakeandrumblecomponent.h and cinemacamerashakeandpadrumblecomponent.h (partial): shakes, played
// from curves and by cinematics.
#pragma once
#include "code/engine/entity/entity.h"

// code/engineservices/curveobj.h
class CCurveObj {
public:
    float GetValue(float x) const;
};
struct TCurveHandle {
    void* m_resource;  // these two are our names
    CCurveObj** m_curve;
};

// One curve being played.
class CCameraShakeAndPadRumbleCurves {
public:
    __forceinline float GetValue() const {  // our name
        if (!m_curve.m_resource || !m_curve.m_curve || !*m_curve.m_curve || m_elapsedTime < 0.0f ||
            m_elapsedTime > m_curveDuration)
            return 0.0f;
        return (*m_curve.m_curve)->GetValue(m_elapsedTime);
    }

    bool m_isCurvePlaying;
    float m_elapsedTime;
    float m_curveDuration;
    TCurveHandle m_curve;
};
FC4_SIZE(CCameraShakeAndPadRumbleCurves, 0x20);

class CCameraShakeAndPadRumbleComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

private:
    enum ECameraShakeAndRumble {
        ECamera_Roll,
        ECamera_Pitch,
        ECamera_Yaw,
        ECamera_PosX,
        ECamera_PosY,
        ECamera_PosZ,
        ERumble_HF,
        ERumble_LF,
        ERumble_LT,
        ERumble_RT,
        EColor_Blend,
        ECameraShakeAndRumble_Max,
    };
    enum { MAX_NUMBER_OF_EVENT_QUEUED = 3 };

    struct SQueuedShakeAndRumbleEvents {
        void AdvanceTime(float deltaTime);

        CCameraShakeAndPadRumbleCurves m_cameraAndRumbleEffects[ECameraShakeAndRumble_Max];
        ndVec_tpl<float, 3> m_color;
        float m_timeStamp;
        bool m_isEventRunning;
        float m_eventIntensityModifierL;
        float m_eventIntensityModifierH;
        float m_eventIntensityModifierT;
        float m_eventIntensityModifierCam;
    };
    FC4_SIZE(SQueuedShakeAndRumbleEvents, 0x188);

    void UpdateCameraMovement();
    // Of the shakes playing, the value furthest from 0.
    float GetCurrentHighestValue(ECameraShakeAndRumble effect) const;

    void* m_gameRulesStateObserver;
    SQueuedShakeAndRumbleEvents m_eventQueue[MAX_NUMBER_OF_EVENT_QUEUED];
    char unk_4B8[0x50];

public:
    ndAngle3<float> m_cameraOffset;
    ndVec_tpl<float, 3> m_cameraOffsetPos;
};
FC4_OFFSET(CCameraShakeAndPadRumbleComponent, m_cameraOffset, 0x508);

class CCinemaCameraShakeAndPadRumbleComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    char unk_18[0x18];
    ndAngle3<float> m_cameraOffset;
    char unk_3C[0x18];
    float m_fovOffset;
};
FC4_OFFSET(CCinemaCameraShakeAndPadRumbleComponent, m_cameraOffset, 0x30);
FC4_OFFSET(CCinemaCameraShakeAndPadRumbleComponent, m_fovOffset, 0x54);
