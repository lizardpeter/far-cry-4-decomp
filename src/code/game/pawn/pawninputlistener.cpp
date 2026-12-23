// code/game/pawn/pawninputlistener.cpp (partial): from the look action to the angles the pawn wants. Pitch is x, yaw is z.
// The classes of other files are declared here with only what this file uses; they belong in headers of their own.
#include "fc4.h"

extern "C" float fmodf(float x, float y);
FC4_CRT float sqrtf(float x);

class CPawnInputListener;

template <typename F>
class ndAngle {
public:
    static constexpr F PI = F(3.1415926535897932);
    static constexpr F TWO_PI = F(6.2831853071795865);
    static constexpr F DEG_TO_RAD = F(0.017453292519943295);
    static constexpr F RAD_TO_DEG = F(180) / PI;  // as float one step under the nearest to 180 / pi

    void SnapPI();  // into (-pi, pi]

    F m_value;
};

template <typename F>
class ndAngle3;
template <>
class ndAngle3<float> {
public:
    ndAngle<float> x, y, z;
    FC4_EXTERN_MEMBER const ndAngle3 Angle3Zero;
};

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

class CTimer {
public:
    char unk_0[0x60];
    double m_slowmoFactor;

protected:
    FC4_EXTERN_MEMBER CTimer* ms_instance;
    friend class CPawnInputListener;
};

class IGameModeManager {
public:
    char unk_0[0xB0];
    bool m_hasCurrentGameMode;  // our name

protected:
    FC4_EXTERN_MEMBER IGameModeManager* ms_instance;
    friend class CSlowMotionManager;
};

class CSlowMotionManager {
public:
    // The vtable's slots before the one used.
    virtual void unk_v00(); virtual void unk_v01(); virtual void unk_v02(); virtual void unk_v03(); virtual void unk_v04();
    virtual void unk_v05(); virtual void unk_v06(); virtual void unk_v07(); virtual void unk_v08(); virtual void unk_v09();
    virtual void unk_v10(); virtual void unk_v11(); virtual void unk_v12(); virtual void unk_v13(); virtual void unk_v14();
    virtual void unk_v15(); virtual void unk_v16(); virtual void unk_v17(); virtual void unk_v18(); virtual void unk_v19();
    virtual void unk_v20(); virtual void unk_v21(); virtual void unk_v22(); virtual void unk_v23(); virtual void unk_v24();
    virtual void unk_v25(); virtual void unk_v26(); virtual void unk_v27(); virtual void unk_v28(); virtual void unk_v29();
    virtual float GetSlowMotionAimSpeedMultiplier() const = 0;

    __forceinline static CSlowMotionManager* GetInstance() {  // our name
        return IGameModeManager::ms_instance->m_hasCurrentGameMode ? ms_currentGameModeInstance : nullptr;
    }

private:
    FC4_EXTERN_MEMBER CSlowMotionManager* ms_currentGameModeInstance;
};

class CStringID {
public:
    uint32 m_value;
};
class CDynamicType {
public:
    struct SHierarchyInfo {
        const char* m_name;
        uint32 m_depth;
        uint32 unk_C;
        CStringID m_ids[8];  // the bases', then the class's own; as many as it has
    };
};
class CEntityComponent;

class CEntity {
public:
    CEntityComponent* GetComponent(const CStringID& type) const;
};

class CPawnFirstPersonCoverComponent {
public:
    static const CDynamicType::SHierarchyInfo* GetClassHierarchyInfo();
    char unk_0[0x5A0];
    bool m_isActive;  // our name
};

class CEntityProxy {
public:
    static CEntityProxy* GetInvalidProxy();
    __forceinline void DecRef() {
        if (--m_refCounter == 0)
            Delete();
    }

    uint64 m_entityId;
    uint32 m_refCounter;
    CEntity* m_entity;

private:
    void Delete();
};

template <typename T>
class TEntityHandle {
public:
    __forceinline TEntityHandle() : m_proxy(CEntityProxy::GetInvalidProxy()) { ++m_proxy->m_refCounter; }
    __forceinline ~TEntityHandle() { m_proxy->DecRef(); }
    __forceinline TEntityHandle& operator=(const TEntityHandle& h) {
        ++h.m_proxy->m_refCounter;
        m_proxy->DecRef();
        m_proxy = h.m_proxy;
        return *this;
    }

    CEntityProxy* m_proxy;
};

class CRecoilInfo {
public:
    ndAngle<float> m_deflection;
    ndAngle<float> m_leftNoise, m_rightNoise;
    float m_achieveRecoilTime;
    bool m_shot;
    ndAngle<float> m_leftRoll, m_rightRoll;
    float m_yOffset, m_maxYOffset;
    void* m_yOffsetCurve[2];
};
template <class T>
class CInterpolatingData {
public:
    T m_desired;
    T m_effective;
};

class CWeapon {
public:
    CInterpolatingData<CRecoilInfo>& GetRecoil();
};
class CInventoryViewPawn {
public:
    CWeapon* GetEquippedWeapon() const;
};

class CPawnSkills {
public:
    char unk_0[9];
    unsigned char m_internBool1;  // bit 0: sprinting
    char unk_A[0x80 - 0xA];
    bool m_aimHelperActivated;  // m_zoomFOV's
    char unk_81[0x17D - 0x81];
    bool m_useIronSight;  // the effective one
    char unk_17E[0x18C - 0x17E];
    float m_coverLookSpeedMultiplier;
    float m_coverLookSpeedMultiplierIronSight;
    char unk_194[0x1A0 - 0x194];
    float m_intuitionFactor;
    char unk_1A4[0x1EC - 0x1A4];
    bool m_inventoryWheelOpen;
    bool m_craftingWheelOpen;
    bool m_coopComWheelOpen;
};
FC4_OFFSET(CPawnSkills, m_intuitionFactor, 0x1A0);
FC4_OFFSET(CPawnSkills, m_coopComWheelOpen, 0x1EE);

class CPawnBody {
public:
    char unk_0[0x78];
    float m_aimSpeedModifier;
    char unk_7C[0xC4 - 0x7C];
    float m_sprintingTurnModifier;
};
FC4_OFFSET(CPawnBody, m_sprintingTurnModifier, 0xC4);

class CPawnDataContainer {
public:
    char unk_0[0x8C];
    ndAngle3<float> m_lookAngles;
    ndAngle3<float> m_aimAngles;
    float m_lookDistance;
    float m_aimDistance;
    char unk_AC[0x1D4 - 0xAC];
    float m_lookStickValues[2];
};
FC4_OFFSET(CPawnDataContainer, m_lookStickValues, 0x1D4);

class CPawn {
public:
    CPawnDataContainer& GetDesiredData();
    const CPawnDataContainer& GetEffectiveData() const;
    CPawnBody& GetBody();
    CPawnSkills& GetSkills();
    CInventoryViewPawn* GetInventoryView();
    bool IsBehindCover() const;

    void* unk_0;
    CEntityProxy* m_entity;
};
class CMountedWeapon {
public:
    static CMountedWeapon* GetCurrentMountedWeapon(CPawn* pawn);
};

class CProfileSpecificGameConfig {
public:
    char unk_0[0x74];
    float m_lookSensitivityX;
    float m_lookSensitivityY;
    float m_lookSensitivity;
    float m_mouseAcceleration;
    uint32 m_mouseAccelerationOn;
    uint32 m_mouseInvertY;
    uint32 m_mouseInvertYFlying;
    float m_mouseLookSensitivity;
    uint32 m_lookInvertX;
    uint32 m_lookInvertY;
};

class CInputAxisValue {
public:
    __forceinline float GetAxisValue(uint32 axis) const { return axis < m_usedAxis ? m_axisValue[axis] : 0.0f; }

    float m_axisValue[3];
    float m_rawAxisValue[3];
    uint32 m_usedAxis;
};

class ITerminalInputListener {
public:
    struct SContext;
};

class CPawnInputListener : public ITerminalInputListener {
private:
    void UpdateLook(float deltaTime);
    void FollowEnemy(float deltaTime, ndAngle3<float>& angles);
    void ProcessLook(const CInputAxisValue& axisValue, SContext& context);
    void ProcessLookPOV(const CInputAxisValue& axisValue);
    void ApplyAimingAccelDecel(float& x, float& y, float accelX, float accelY, float maxChangeX, float maxChangeY,
                               float deltaTime);

    char unk_0[0xAC];
    float m_LastUpDown;
    float m_LastLeftRight;
    float m_LastLookXAccelerated;
    float m_LastLookYAccelerated;
    char unk_BC[0xE6 - 0xBC];
    bool m_lookInputReceived;
    bool m_lookLocked;
    bool m_LookIsMouseInput;
    bool m_blockLookLeft;
    bool m_blockLookRight;
    bool m_blockLookUpDown;
    bool m_followEnemy;
    char unk_ED[0x104 - 0xED];
    float m_lookUpDown;
    float m_lookLeftRight;
    bool m_sprintLocked;
    char unk_10D[0x124 - 0x10D];
    Gear::Vector2<float> m_lookPOV;
    bool m_lookPOVEnabled;
    char unk_12D[0x140 - 0x12D];
    float m_lastEnemyPosition[3];
    char unk_14C[0x178 - 0x14C];
    TEntityHandle<CEntity> m_lastEnemyEntity;
    char unk_180[8];
    CPawn* m_pawn;
    CProfileSpecificGameConfig* m_gamerProfileConfig;

    static void CheckLayout();
};

// 180C53690  pawninputlistener.cpp:1754  A stick's value is a turn rate, in half turns a second; the mouse's is the turn of
// this frame, in half turns. The stick's is averaged with the last frame's while it grows.
void CPawnInputListener::UpdateLook(float deltaTime) {
    bool isIntuitionOn = m_pawn->GetSkills().m_intuitionFactor > 0.0f;
    float slowmoFactor = static_cast<float>(CTimer::ms_instance->m_slowmoFactor);
    float lookTime = deltaTime;
    if (slowmoFactor > 0.0f && slowmoFactor < 1.0f && isIntuitionOn)
        lookTime = deltaTime / slowmoFactor;
    float speedMultiplier = 1.0f;
    if (CSlowMotionManager* slowMotion = CSlowMotionManager::GetInstance()) {
        if (!isIntuitionOn)
            speedMultiplier = slowMotion->GetSlowMotionAimSpeedMultiplier();
    }

    float yaw, pitch;
    float leftRight = m_lookLeftRight;
    float upDown = m_lookUpDown;
    if (m_LookIsMouseInput) {
        pitch = upDown * lookTime / deltaTime;
        yaw = leftRight * lookTime * (-1.0f / deltaTime);
    } else if (upDown * upDown + leftRight * leftRight >
               m_LastUpDown * m_LastUpDown + m_LastLeftRight * m_LastLeftRight) {
        pitch = (m_LastUpDown + upDown) * 0.5f * lookTime;
        yaw = -(m_LastLeftRight + leftRight) * 0.5f * lookTime;
    } else {
        pitch = upDown * lookTime;
        yaw = -(leftRight * lookTime);
    }
    speedMultiplier *= 180.0f;
    m_LastUpDown = upDown;
    m_LastLeftRight = leftRight;
    pitch *= speedMultiplier;  // degrees from here
    yaw *= speedMultiplier;

    CPawnDataContainer& desired = m_pawn->GetDesiredData();
    ndAngle3<float> angles = m_pawn->GetEffectiveData().m_lookAngles;
    const CPawnSkills& skills = m_pawn->GetSkills();
    if (!skills.m_inventoryWheelOpen && !skills.m_craftingWheelOpen && !skills.m_coopComWheelOpen) {
        angles.z.m_value += yaw * ndAngle<float>::DEG_TO_RAD;
        if (pitch < 0.0f) {
            // looking down takes away the recoil first
            if (CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon()) {
                CRecoilInfo recoil = weapon->GetRecoil().m_desired;
                float deflection = recoil.m_deflection.m_value;
                if (__builtin_fabsf(deflection) > 1e-06f) {
                    float rest = deflection * ndAngle<float>::RAD_TO_DEG + pitch;
                    if (rest >= 0.0f) {
                        pitch = 0.0f;
                    } else {
                        pitch = rest;
                        rest = 0.0f;
                    }
                    recoil.m_deflection.m_value = rest * ndAngle<float>::DEG_TO_RAD;
                    weapon->GetRecoil().m_desired = recoil;
                }
            }
        }
        angles.x.m_value += pitch * ndAngle<float>::DEG_TO_RAD;
    }

    if (m_followEnemy) {
        FollowEnemy(deltaTime, angles);
    } else {
        m_lastEnemyPosition[0] = m_lastEnemyPosition[1] = 0.0f;
        m_lastEnemyEntity = TEntityHandle<CEntity>();
        m_lastEnemyPosition[2] = 0.0f;
    }

    angles.x.SnapPI();
    angles.y.SnapPI();
    angles.z.SnapPI();
    desired.m_lookAngles = angles;
    desired.m_aimAngles = angles;
    desired.m_lookDistance = 100.0f;
    desired.m_aimDistance = 100.0f;
}

// 180C2D6C0  pawninputlistener.cpp:3272  For sticks only. Limits how fast the value grows, then how fast it changes. The
// parameters' names are ours.
void CPawnInputListener::ApplyAimingAccelDecel(float& x, float& y, float accelX, float accelY, float maxChangeX,
                                               float maxChangeY, float deltaTime) {
    float lastX = m_LastLookXAccelerated;
    float lastY = m_LastLookYAccelerated;
    if (x * lastX < 0.0f || __builtin_fabsf(x) <= 1e-05f)
        m_LastLookXAccelerated = 0.0f;
    if (y * lastY < 0.0f || __builtin_fabsf(y) <= 1e-05f)
        m_LastLookYAccelerated = 0.0f;

    float limitX = __builtin_fabsf(m_LastLookXAccelerated) + accelX * deltaTime;
    if (limitX >= __builtin_fabsf(x))
        limitX = __builtin_fabsf(x);
    float limitY = __builtin_fabsf(m_LastLookYAccelerated) + accelY * deltaTime;
    if (limitY >= __builtin_fabsf(y))
        limitY = __builtin_fabsf(y);
    float length = sqrtf(y * y + x * x);
    if (length != 0.0f) {
        float inverse = 1.0f / length;
        x = inverse * x;
        y = inverse * y;
        float limited = sqrtf(limitY * limitY + limitX * limitX);
        x = limited * x;
        y = limited * y;
    }

    float changeX = x - lastX;
    float changeY = y - lastY;
    float change = sqrtf(changeY * changeY + changeX * changeX);
    if (change != 0.0f) {
        float inverse = 1.0f / change;
        float stepX = maxChangeX * deltaTime;
        if (change < stepX)
            stepX = change;
        float stepY = maxChangeY * deltaTime;
        if (change < stepY)
            stepY = change;
        x = changeX * inverse * stepX + lastX;
        y = stepY * (changeY * inverse) + lastY;
    }
    m_LastLookXAccelerated = x;
    m_LastLookYAccelerated = y;
}

// 180C3A230  pawninputlistener.cpp:3354
void CPawnInputListener::ProcessLook(const CInputAxisValue& axisValue, SContext&) {
    if (axisValue.m_usedAxis < 2 || m_lookLocked)
        return;
    if (!m_lookPOVEnabled ||
        (Gear::Vector2<float>::ZERO.x == m_lookPOV.x && Gear::Vector2<float>::ZERO.y == m_lookPOV.y)) {
        float sensitivity = 1.0f, sensitivityX = 1.0f, sensitivityY = 1.0f;
        uint32 invertX = 0, invertY = 0;
        if (const CProfileSpecificGameConfig* config = m_gamerProfileConfig) {
            if (m_LookIsMouseInput) {
                sensitivity = config->m_mouseLookSensitivity;
                invertY = config->m_mouseInvertY;
            } else {
                sensitivity = config->m_lookSensitivity;
                sensitivityX = config->m_lookSensitivityX;
                sensitivityY = config->m_lookSensitivityY;
                invertX = config->m_lookInvertX;
                invertY = config->m_lookInvertY;
            }
        }
        float signX = invertX ? -1.0f : 1.0f;
        float signY = invertY ? -1.0f : 1.0f;
        m_lookLeftRight = axisValue.GetAxisValue(0) * signX;
        m_lookUpDown = axisValue.GetAxisValue(1) * signY;

        if (!CMountedWeapon::GetCurrentMountedWeapon(m_pawn)) {
            float leftRight = m_lookLeftRight, upDown = m_lookUpDown;
            CPawnDataContainer& desired = m_pawn->GetDesiredData();
            desired.m_lookStickValues[0] = leftRight;
            desired.m_lookStickValues[1] = upDown;
        }

        if (m_blockLookUpDown)
            m_lookUpDown = 0.0f;
        if (m_blockLookLeft && m_lookLeftRight < 0.0f)
            m_lookLeftRight = 0.0f;
        if (m_blockLookRight && m_lookLeftRight > 0.0f)
            m_lookLeftRight = 0.0f;
        m_lookPOV.y = axisValue.GetAxisValue(1) * signY;
        m_lookPOV.x = -(axisValue.GetAxisValue(0) * signX);

        const CPawnSkills& skills = m_pawn->GetSkills();
        if (!skills.m_aimHelperActivated) {
            m_lookUpDown *= sensitivityY * sensitivity;
            m_lookLeftRight *= sensitivityX * sensitivity;
        }
        float aimSpeedModifier = m_pawn->GetBody().m_aimSpeedModifier;
        m_lookLeftRight *= aimSpeedModifier;
        m_lookUpDown *= aimSpeedModifier;
        if (!m_sprintLocked && skills.m_internBool1 & 1)
            m_lookLeftRight *= m_pawn->GetBody().m_sprintingTurnModifier;

        const CDynamicType::SHierarchyInfo* type = CPawnFirstPersonCoverComponent::GetClassHierarchyInfo();
        auto* cover = reinterpret_cast<CPawnFirstPersonCoverComponent*>(
            m_pawn->m_entity->m_entity->GetComponent(type->m_ids[2]));
        if (m_pawn->IsBehindCover() && cover && cover->m_isActive) {
            float multiplier =
                skills.m_useIronSight ? skills.m_coverLookSpeedMultiplierIronSight : skills.m_coverLookSpeedMultiplier;
            m_lookLeftRight *= multiplier;
            m_lookUpDown *= multiplier;
        }

        if (__builtin_fabsf(m_lookUpDown) > 0.1f && __builtin_fabsf(m_lookLeftRight) > 0.1f)
            m_lookPOVEnabled = false;
    }
    if (axisValue.GetAxisValue(0) != 0.0f || axisValue.GetAxisValue(1) != 0.0f)
        m_lookInputReceived = true;
}

// 180C36C20  pawninputlistener.cpp:3494  Looks another way without turning, on a pad with a hat or stick for it.
void CPawnInputListener::ProcessLookPOV(const CInputAxisValue& axisValue) {
    if (axisValue.m_usedAxis < 2)
        return;
    m_lookUpDown = 0.0f;
    m_lookLeftRight = 0.0f;
    m_lookPOV.y = axisValue.GetAxisValue(1);
    m_lookPOV.x = -axisValue.GetAxisValue(0);
    if (axisValue.GetAxisValue(0) != 0.0f || axisValue.GetAxisValue(1) != 0.0f) {
        m_pawn->GetDesiredData().m_lookAngles = ndAngle3<float>::Angle3Zero;
        m_pawn->GetDesiredData().m_aimAngles = ndAngle3<float>::Angle3Zero;
        m_lookPOVEnabled = true;
        m_lookInputReceived = true;
    }
}

inline void CPawnInputListener::CheckLayout() {
    FC4_OFFSET(CPawnInputListener, m_LookIsMouseInput, 0xE8);
    FC4_OFFSET(CPawnInputListener, m_followEnemy, 0xEC);
    FC4_OFFSET(CPawnInputListener, m_lookUpDown, 0x104);
    FC4_OFFSET(CPawnInputListener, m_lookPOVEnabled, 0x12C);
    FC4_OFFSET(CPawnInputListener, m_lastEnemyEntity, 0x178);
    FC4_OFFSET(CPawnInputListener, m_pawn, 0x188);
    FC4_OFFSET(CPawnInputListener, m_gamerProfileConfig, 0x190);
}
