// code/engine/entity/component/cameracomponent.h (partial): an entity that sees. Its picture is a CSceneCamera.
#pragma once
#include "code/engine/entity/entity.h"
#include "code/engine/terminal/terminalmanager.h"
#include "code/graphicsdatabase/scenegraph/scenecamera.h"

class CBaseEvent {
public:
    char unk_00[0x18];
};
class CEntityMoveEvent : public CBaseEvent {
public:
    EntityId m_targetEntityId;
    CEntityComponent* m_componentToIgnore;
};

class CCameraComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();

    virtual void UnloadAsynchData();
    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual void SetFocus(TEntityHandle<CEntity> entity);
    __forceinline EntityId GetFocus() { return m_focusEntityID; }
    virtual void Activate(ITerminal* terminal);
    virtual void DeActivate();
    virtual void CancelBlend();

    // Starts from the picture of camera, which blending then leaves over the blend time.
    void SetPreviousCamera(TEntityHandle<CEntity> camera);
    // Moves pos and angles (either may be null) back towards the previous camera, less each time.
    void BlendWithPreviousCamera(ndVec_tpl<float, 3>* pos, ndAngle3<float>* angles, float deltaTime);
    void ReSetBlendTime();
    // 0: linear. Otherwise a smooth step to this power.
    void SetSmoothStepFactor(uint32 factor);

    // Radians. Blends in or out over blendTime seconds.
    void EnableFOVOverride(bool enable, float blendTime);
    // The same, but how far the last blend got carries over.
    void EnableFOVOverrideWithMomentum(bool enable, float blendTime);
    void SetFOVOverride(float FOV, float nearFOV);

    CSceneCamera& ModifySceneCamera();
    const CSceneCamera& ReadSceneCamera() const;

    bool OnSwitchToEvent(const CBaseEvent& event);
    bool OnEntityMove(const CEntityMoveEvent& _event);

protected:
    bool m_defaultUpdateFlagSetter;  // an empty object, whose constructor asks for updates after the physics
    bool m_active;
    bool m_isUpdated;
    CSceneObjectHandle<CSceneCamera> m_cameraHandle;
    EntityId m_focusEntityID;
    ndVec_tpl<float, 3> m_previousCameraPos;
    Gear::Quaternion4<float> m_previousCameraRot;
    TEntityHandle<CEntity> m_previousCamera;
    float m_totalBlendTime;
    float m_fov;
    float m_nearFov;
    float m_nearDistance;
    float m_farDistance;
    float m_currentTotalBlendTime;
    float m_blendTime;  // what is left of it
    bool m_enableFovOverride;
    float m_fovOverride;
    float m_nearFovOverride;
    float m_fovOverrideBlendTime;
    float m_fovOverrideDelta;  // how much of the blend time has passed
    ndVec_tpl<float, 3> m_positionFractions;
    ITerminal* m_terminal;
    uint32 m_smoothStepFactor;

private:
    float GetFOVInDeg() const;
    void SetFOVInDeg(float fov);
    float GetNearFOVInDeg() const;
    void SetNearFOVInDeg(float fov);
    void UpdateSceneCamera();

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CCameraComponent, m_focusEntityID, 0x20);
        FC4_OFFSET(CCameraComponent, m_previousCameraRot, 0x40);
        FC4_OFFSET(CCameraComponent, m_fov, 0x5C);
        FC4_OFFSET(CCameraComponent, m_blendTime, 0x70);
        FC4_OFFSET(CCameraComponent, m_fovOverrideDelta, 0x84);
        FC4_OFFSET(CCameraComponent, m_smoothStepFactor, 0xA0);
    }
};
FC4_SIZE(CCameraComponent, 0xB0);
