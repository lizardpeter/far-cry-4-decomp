// code/game/camera/camerapawncomponent.h (partial): the first-person camera. Its entity hangs from the pawn's camera bone;
// each frame, after the physics, it turns the bone's place, the pawn's offsets, shakes and zoom into the scene camera.
#pragma once
#include "code/core/math/perlinnoise.h"
#include "code/game/camera/cameragamecomponent.h"
#include "code/game/pawn/pawn.h"

class CCameraPawnComponent : public CCameraGameComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual void SetFocus(TEntityHandle<CEntity> targetEntity);
    virtual void Activate(ITerminal* terminal);
    virtual void DeActivate();
    virtual void CancelBlend();

    void SetDebugOffset(const ndVec_tpl<float, 3>& vOffset);
    void SetDebugWeaponOffset(const ndVec_tpl<float, 3>& vOffset);
    ndVec_tpl<float, 3> GetDebugWeaponOffset();
    void SetFOVNoise(bool enable);
    void UnLockPosition();
    __forceinline float GetCurrentFOV() const { return m_currentFOV; }  // our name

private:
    void GotoFirstPerson();
    CPawn* GetAttachedPawn();
    // The defaults, without zoom or anything else.
    void UpdateCurrentFOV();
    void UpdateCurrentFOV(CPawnFOV& baseFov, CPawnFOV& zoomFov, CPawnFOV& zoomX2Fov, float typicalFovValue,
                          float& currentFovValue, float deltaTime, CPawn* pawn);
    void UpdateCameraOffset(float deltaTime, CPawn* pawn);
    void UpdateCameraOffsetModifiers(float deltaTime, CPawn* pawn);
    void UpdateDebugOffset();

protected:
    ITerminalInputListener* m_inputListener;
    CStringID m_boneName;
    ndVec_tpl<float, 3> m_debugOffset;
    bool m_enableSeparateNearFOV;
    ndAngle3<float> m_cameraOffset;  // of everything together, this frame
    ndAngle3<float> m_cameraOffsetBlendAngle;
    ndVec_tpl<float, 3> m_cameraOffsetPos;
    ndVec_tpl<float, 3> m_cameraOffsetBlendPos;
    float m_cameraOffsetBlendTime;
    float m_cameraOffsetBlendTimeTotal;
    float m_gotoFirstPersonTime;
    bool m_hasGoneToFirstPerson;
    float m_currentFOV;
    float m_currentNearFOV;
    float m_debugFOV;
    bool m_noiseFOVEnabled;
    float m_noiseTimeCount;
    float m_noiseTarget;
    float m_noiseCurrent;
    CPerlinNoise m_noiseFOVGenerator;
    char m_playerIds[0x10];
    uint32 m_currentPlayerIndex;
    bool m_useLockedPosition;
    ndVec_tpl<float, 3> m_lockedPosition;
    Gear::Quaternion4<float> m_lockedCameraRotation;
    bool m_zoomNearDistanceOn;
    float m_pawnNearDistance;
    float m_zoomNearDistance;
    bool m_closeUpNearDistanceOn;
    float m_closeUpNearDistance;
    bool m_zoomNearDistanceOverrideOn;
    float m_zoomNearDistanceOverride;

private:
    static __forceinline void CheckLayout() {
        FC4_OFFSET(CCameraPawnComponent, m_inputListener, 0xF0);
        FC4_OFFSET(CCameraPawnComponent, m_cameraOffset, 0x10C);
        FC4_OFFSET(CCameraPawnComponent, m_gotoFirstPersonTime, 0x144);
        FC4_OFFSET(CCameraPawnComponent, m_noiseFOVGenerator, 0x168);
        FC4_OFFSET(CCameraPawnComponent, m_useLockedPosition, 0x19C);
        FC4_OFFSET(CCameraPawnComponent, m_lockedCameraRotation, 0x1B0);
        FC4_OFFSET(CCameraPawnComponent, m_zoomNearDistanceOverride, 0x1D8);
    }
};
