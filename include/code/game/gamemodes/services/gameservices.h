// What aiming uses of the services of the running game mode (partial). In the original each has a file of its own.
#pragma once
#include "fc4.h"
#include "virtualcall.h"

class IGameModeManager {
public:
    __forceinline static bool HasCurrentGameMode() { return ms_instance->m_hasCurrentGameMode; }  // our name

protected:
    char unk_0[0xB0];
    bool m_hasCurrentGameMode;  // our name

    FC4_EXTERN_MEMBER IGameModeManager* ms_instance;
};

class CSlowMotionManager {
public:
    __forceinline static CSlowMotionManager* GetInstance() {
        return IGameModeManager::HasCurrentGameMode() ? ms_currentGameModeInstance : nullptr;
    }
    __forceinline float GetSlowMotionAimSpeedMultiplier() const { return CallVirtual<float>(this, 0xF0); }

private:
    FC4_EXTERN_MEMBER CSlowMotionManager* ms_currentGameModeInstance;
};

class CWeaponsService {
public:
    __forceinline static CWeaponsService* GetInstance() {
        return IGameModeManager::HasCurrentGameMode() ? ms_currentGameModeInstance : nullptr;
    }
    __forceinline float GetFocusFireFlickStickThreshold() const { return CallVirtual<float>(this, 0x138); }
    __forceinline float GetIntuitionIronsightLookSensitivityFactor() const { return CallVirtual<float>(this, 0x178); }
    __forceinline uint32 GetMaxRayCastsPerFrame() const { return CallVirtual<uint32>(this, 0x378); }  // our name
    __forceinline void OnTriggerReleased(float time) { CallVirtual<void>(this, 0x400, time); }  // our name

private:
    FC4_EXTERN_MEMBER CWeaponsService* ms_currentGameModeInstance;
};

class CPlayerParamsService {
public:
    // How the look stick answers. The multipliers also apply to the mouse. (Members named by us, by their use.)
    struct SMoveInputs {
        float m_hipAccelX, m_hipAccelY, m_hipMaxChangeX, m_hipMaxChangeY;
        float m_ironSightAccelX, m_ironSightAccelY, m_ironSightMaxChangeX, m_ironSightMaxChangeY;
        float m_maxLookSpeedX, m_maxLookSpeedY;
        float m_maxLookSpeedMountedX, m_maxLookSpeedMountedY;
        bool m_accelerateInIronSight;
        float m_unk_34, m_unk_38;
    };

    __forceinline static CPlayerParamsService* GetInstance() {
        return IGameModeManager::HasCurrentGameMode() ? ms_currentGameModeInstance : nullptr;
    }
    __forceinline float GetBulletSpreadMultiplier() const { return CallVirtual<float>(this, 0x440); }  // our name
    __forceinline const SMoveInputs& GetMoveInputs() const { return CallVirtual<const SMoveInputs&>(this, 0x4E0); }

private:
    FC4_EXTERN_MEMBER CPlayerParamsService* ms_currentGameModeInstance;
};
FC4_SIZE(CPlayerParamsService::SMoveInputs, 0x3C);

class CGameControllerManager {
public:
    __forceinline static CGameControllerManager* GetInstance() { return ms_instance; }

    void* unk_0;
    bool m_networkGame;

protected:
    FC4_EXTERN_MEMBER CGameControllerManager* ms_instance;
};

class CSessionManager {
public:
    __forceinline static CSessionManager* GetInstance() { return ms_instance; }
    bool IsHostingCurrentSession() const;

protected:
    FC4_EXTERN_MEMBER CSessionManager* ms_instance;
};
