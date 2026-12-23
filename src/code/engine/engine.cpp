// The per-frame part of code/engine/engine.cpp. Start-up, shutdown and the network's threads aren't here yet.
#include "code/engine/engine.h"
#include "code/engineservices/engineservices.h"
#include "code/engineservices/timer/budgettimer.h"
#include "code/engineservices/timer/timer.h"
#include "code/graphicsrenderer/renderer/scenerendererfacade.h"

enum ESequenceUpdateFlags {
    UF_PrePhysics_PreEntity = 0x10000,
    UF_PrePhysics_PostEntity = 0x20000,
    UF_PostPhysics_PostEntity = 0x40000,
};
enum EEntityUpdateStep { EEntityUpdateStep_PrePhysics, EEntityUpdateStep_PostPhysics };
enum EEntityUpdateFlags { EEntityUpdateFlags_PrePhysics = 1, EEntityUpdateFlags_PostPhysics = 2 };

// The systems a frame updates, each only as far as it is used here.
class CNotificationManagerBase {
protected:
    virtual void Update();
    virtual ~CNotificationManagerBase();
    virtual void NotifyClients();
};
class CNomadNotificationManager : public CNotificationManagerBase {
    FC4_SINGLETON(CNomadNotificationManager)
    void SendNotification(uint32 notification);
};
enum { eNotification_InputEnabled = 0x1B, eNotification_InputDisabled = 0x1C };  // our names

class CPhysWorld {
    FC4_SINGLETON(CPhysWorld)
    void StartOfFrame();
    void ProcessExplosions();
    void TimeStepBegin(float frameTime);  // empty in this build
    void PreTimeStep();
    void TimeStepThreadable(float frameTime);
    void PostTimeStep();
    void TimeStepEnd(float frameTime);
};
class CBaseWorld {
    FC4_SINGLETON(CBaseWorld)
};
class CWorld : public CBaseWorld {
public:
    static __forceinline CWorld* GetInstance() { return static_cast<CWorld*>(ms_instance); }
    void Update(int updateFlags);
    void UpdateSynchSector();
    int GetPlayerEntityLoadingRingRadius() const;
    int GetPlayerTerrainLoadingRingRadius() const;

    unsigned char unk_000[0x280];
    int m_sectorCountX;  // our names for the three
    int m_sectorCountY;
    int m_sectorSize;
};
FC4_OFFSET(CWorld, m_sectorSize, 0x288);
class C3DEngine {
    FC4_SINGLETON(C3DEngine)
    void PreUpdate();  // empty in this build
    void Update(float frameTime, int updateFlags);
    void SetPlayerEntityLoadingRingRadius(float radius);
    void SetPlayerTerrainLoadingRingRadius(float radius);
};
class CTerminalManager {
    FC4_SINGLETON(CTerminalManager)
    void Update(uint32 updateFlags);
};
class IGameModeManager {
    FC4_SINGLETON(IGameModeManager)
};
class CGameModeManager : public IGameModeManager {
public:
    static __forceinline CGameModeManager* GetInstance() { return static_cast<CGameModeManager*>(ms_instance); }
    void Update(float frameTime);
    void PostUpdate(float frameTime);
};
class CMigrationController {
    FC4_SINGLETON(CMigrationController)
    void Update(float frameTime);
};
class CEngineServicesConfig {
    FC4_SINGLETON(CEngineServicesConfig)
    bool IsOutOfOrderUpdate() const;
};
class CUiManager {
    FC4_SINGLETON(CUiManager)
    void Tick(float frameTime);
    void Render();  // empty in this build
};
class CSequenceManager {
    FC4_SINGLETON(CSequenceManager)
    void Update(float frameTime, ESequenceUpdateFlags flags);
};
class MSAnim {
    FC4_SINGLETON(MSAnim)
    void Update(float frameTime);
};
class CTextureStreamingManagerImp {
    void UpdateStreamingTextures();
    void StreamNewTextures();
    friend class CTextureStreamingManager;
};
class CTextureStreamingManager {
public:
    static __forceinline CTextureStreamingManager* GetInstance() { return ms_instance; }
    __forceinline void Update(float) {
        if (m_imp) {
            m_imp->UpdateStreamingTextures();
            m_imp->StreamNewTextures();
        }
    }

private:
    FC4_EXTERN_MEMBER CTextureStreamingManager* ms_instance;

public:
    void* unk_00;
    CTextureStreamingManagerImp* m_imp;
};
class CEntitySystem {
    FC4_SINGLETON(CEntitySystem)
    void Update(float frameTime, EEntityUpdateStep step);
    void DestroyCondemnedEntities(bool all);

    unsigned char unk_000[0xC0];
    bool m_isInAIUpdate;  // our name
};
class CEntityGroupManager {
    FC4_SINGLETON(CEntityGroupManager)
    void Update(float frameTime, EEntityUpdateFlags flags);
};
class CAmbianceManager {
    FC4_SINGLETON(CAmbianceManager)
    void Update();
};
class CSoundOcclusionManager {
    FC4_SINGLETON(CSoundOcclusionManager)
    void Update(float frameTime);
};
class CScriptCallbackSystem {
    FC4_SINGLETON(CScriptCallbackSystem)
    void Update();
};
class CDominoDelayManager {
    FC4_SINGLETON(CDominoDelayManager)
    void Update(float frameTime);
};
class CDominoTickManager {
    FC4_SINGLETON(CDominoTickManager)
    void Update(float frameTime);
};
class CDominoSoundManager {
    FC4_SINGLETON(CDominoSoundManager)
    void Update(float frameTime);
};
class CDominoRealTreeManager {
    FC4_SINGLETON(CDominoRealTreeManager)
    void Update(float frameTime);
};
class CDominoWaterLevelManager {
    FC4_SINGLETON(CDominoWaterLevelManager)
    void Update(float frameTime);
};
class CDominoPositionModifierManager {
    FC4_SINGLETON(CDominoPositionModifierManager)
    void Update(float frameTime);
};
class CMissionZoneMgr {
    FC4_SINGLETON(CMissionZoneMgr)
    virtual ~CMissionZoneMgr();
    virtual void GetHierarchyInfo();
    virtual void unk_10();
    virtual void GetDescriptor();
    virtual void Update(float frameTime);
};
class IAIEngine {
public:
    static __forceinline IAIEngine* GetInstance() { return ms_instance; }
    virtual ~IAIEngine();
    virtual void PreUpdate(float frameTime);
    virtual void Update(float frameTime);
    virtual void Update_Paused();
    virtual void PostUpdate(float frameTime);

private:
    FC4_EXTERN_MEMBER IAIEngine* ms_instance;
};
class CGSFPlugin {
    FC4_SINGLETON(CGSFPlugin)
    void Update(float frameTime, uint32 step);  // empty in this build
};
class CDynamicEntityLimiter {
    FC4_SINGLETON(CDynamicEntityLimiter)
    void Update(EEntityUpdateFlags flags);
};
class CTriggerManager {
    FC4_SINGLETON(CTriggerManager)
    void PostPhysicUpdate();
};
class IDuniaTreePhysMgr {
    FC4_SINGLETON(IDuniaTreePhysMgr)
};
class CDuniaTreePhysMgr : public IDuniaTreePhysMgr {
public:
    static __forceinline CDuniaTreePhysMgr* GetInstance() { return static_cast<CDuniaTreePhysMgr*>(ms_instance); }
    void PostPhysUpdate();
};
class CDuniaTreeFxMgr {
    FC4_SINGLETON(CDuniaTreeFxMgr)
    void PostPhysUpdate();
};
class RTcManager {
public:
    void AdvanceTime(float frameTime, int updateFlags);
    void PostUpdate(float frameTime, int updateFlags);
    FC4_EXTERN_MEMBER RTcManager* RTManager;
};
class CCameraTrackRecorder {
public:
    void Update(float frameTime);

    unsigned char unk_00[0x10];
    bool m_isRecording;  // our name
};
class CCameraTracker {
    FC4_SINGLETON(CCameraTracker)
    __forceinline void Update() {
        if (m_curCameraTrackRecorder && m_curCameraTrackRecorder->m_isRecording)
            m_curCameraTrackRecorder->Update(CTimer::GetInstance()->GetFrameGameTime());
    }

    void* unk_00;
    ndVector<void*> m_cameraTracksList;
    CCameraTrackRecorder* m_curCameraTrackRecorder;
};
class CEntityWindManager {
    FC4_SINGLETON(CEntityWindManager)
    void Update(float frameTime);
};
class ISoundSystem {
public:
    virtual void Initialize();
    virtual void Shutdown();
    virtual void ReloadProjectData();
    virtual void Update(float frameTime, unsigned int frameId, bool unk_3);
};
ISoundSystem* GetSoundSystem();
class CBufferFrameID {
public:
    static void Increment3DFrameID();
    static __forceinline unsigned int Get3DFrameID() { return m_id3DFrame; }

private:
    FC4_EXTERN_MEMBER unsigned int m_id3DFrame;
};
class CDecalManager {
    FC4_SINGLETON(CDecalManager)
    void Update();
};
class CSubtitleManager {
    FC4_SINGLETON(CSubtitleManager)
    void Update(float frameTime);
};
class CCommandRequestManager {
    FC4_SINGLETON(CCommandRequestManager)
    void Update();
};
class CCommandManager {
    FC4_SINGLETON(CCommandManager)
    void Update(float milliseconds);
};
class CParticlesSystemMgr {
    FC4_SINGLETON(CParticlesSystemMgr)
    void FinalizeUpdate();
};
class CArchetypeLoader {
    FC4_SINGLETON(CArchetypeLoader)
    void Update();
};
class CMotionClothManager {
    FC4_SINGLETON(CMotionClothManager)
    void Update(float frameTime);  // empty in this build
    static void EndProfile();      // empty in this build
};
namespace storm {
class Core {
public:
    enum UpdateType { PreMainUpdate = 1, PostMainUpdate = 2, SingleUpdate = 3 };
};
}  // namespace storm
class CStormCore {
    FC4_SINGLETON(CStormCore)
    void MainUpdate();
    void NetworkUpdate(storm::Core::UpdateType type);
    bool NetworkThread_Update(storm::Core::UpdateType type);
    void NetworkThread_WaitForDoneEvent();
};
class CSessionManager {
    FC4_SINGLETON(CSessionManager)
    void Update(float milliseconds);
};
class COnlineServicesManager {
    FC4_SINGLETON(COnlineServicesManager)
    void Update(float milliseconds);
};

// 18083BE60  code/engine/engine.cpp:2711
void CEngine::OnlinePreUpdate() {
    m_kickNetworkThreadThisFrame = false;
    if (IsUpdating(EEngineUpdateFlags_OnlineEngine) && CStormCore::GetInstance() &&
        !CEngineServices::GetInstance()->IsEditorMode())
        m_kickNetworkThreadThisFrame = CStormCore::GetInstance()->NetworkThread_Update(storm::Core::PreMainUpdate);
}

// 180859260  code/engine/engine.cpp:2730
void CEngine::UpdatePrePhys_Step1(int updateFlags) {
    updateFlags &= m_updateFlagsMask;
    if ((m_updateFlags & EEngineUpdateFlags_Input) != (updateFlags & EEngineUpdateFlags_Input)) {
        CNomadNotificationManager::GetInstance()->SendNotification(
            updateFlags & EEngineUpdateFlags_Input ? eNotification_InputEnabled : eNotification_InputDisabled);
    }
    m_updateFlags = updateFlags;
    CheckSystemEvent();

    CPhysWorld::GetInstance()->StartOfFrame();
    CBudgetTimer::GetInstance()->Reset();
    CWorld::GetInstance()->Update(0);
    C3DEngine::GetInstance()->PreUpdate();
    CEngineServices::GetInstance()->Update(IsUpdating(EEngineUpdateFlags_ScriptSystem));
    CTerminalManager::GetInstance()->Update(m_updateFlags);

    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    CGameModeManager::GetInstance()->Update(frameTime);
    CMigrationController::GetInstance()->Update(frameTime);
    if (!CEngineServicesConfig::GetInstance()->IsOutOfOrderUpdate())
        CUiManager::GetInstance()->Tick(CTimer::GetInstance()->GetFrameSysTimeNoSlowmo());
    if (IsUpdating(EEngineUpdateFlags_CinemaSystem) || IsUpdating(EEngineUpdateFlags_PostFXSystem))
        CSequenceManager::GetInstance()->Update(frameTime, UF_PrePhysics_PreEntity);
    MSAnim::GetInstance()->Update(frameTime);
    if (CTextureStreamingManager::GetInstance())
        CTextureStreamingManager::GetInstance()->Update(frameTime);
}

// 18083CBF0  code/engine/engine.cpp:2850
void CEngine::UpdatePrePhys_Entity() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    CEntitySystem::GetInstance()->Update(frameTime, EEntityUpdateStep_PrePhysics);
    CEntityGroupManager::GetInstance()->Update(frameTime, EEntityUpdateFlags_PrePhysics);
}

// 18083CC40  code/engine/engine.cpp:2865
void CEngine::UpdatePrePhys_Step2() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    if (IsUpdating(EEngineUpdateFlags_CinemaSystem) || IsUpdating(EEngineUpdateFlags_PostFXSystem))
        CSequenceManager::GetInstance()->Update(frameTime, UF_PrePhysics_PostEntity);
    if (IsUpdating(EEngineUpdateFlags_SoundSystem)) {
        CAmbianceManager::GetInstance()->Update();
        CSoundOcclusionManager::GetInstance()->Update(frameTime);
    }
    CPhysWorld::GetInstance()->ProcessExplosions();
    if (IsUpdating(EEngineUpdateFlags_AI)) {
        CScriptCallbackSystem::GetInstance()->Update();
        CDominoDelayManager::GetInstance()->Update(frameTime);
        CDominoTickManager::GetInstance()->Update(frameTime);
        CDominoSoundManager::GetInstance()->Update(frameTime);
        CDominoRealTreeManager::GetInstance()->Update(frameTime);
        CMissionZoneMgr::GetInstance()->Update(frameTime);
        if (CDominoWaterLevelManager::GetInstance())
            CDominoWaterLevelManager::GetInstance()->Update(frameTime);
        IAIEngine::GetInstance()->PreUpdate(frameTime);
    }
    if (IsUpdating(EEngineUpdateFlags_Gsf))
        CGSFPlugin::GetInstance()->Update(frameTime, 0);
    if (IsUpdating(EEngineUpdateFlags_Physics))
        CPhysWorld::GetInstance()->TimeStepBegin(frameTime);
    CDynamicEntityLimiter::GetInstance()->Update(EEntityUpdateFlags_PrePhysics);
    if (CDominoPositionModifierManager::GetInstance())
        CDominoPositionModifierManager::GetInstance()->Update(frameTime);
}

// 18083FBB0  code/engine/engine.cpp:2930
void CEngine::UpdatePhys() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    CPhysWorld::GetInstance()->PreTimeStep();
    if (IsUpdating(EEngineUpdateFlags_Physics) &&
        CWorld::GetInstance()->m_sectorCountY * CWorld::GetInstance()->m_sectorCountX > 0) {
        if (IsUpdating(EEngineUpdateFlags_AI)) {
            CPhysWorld::GetInstance()->TimeStepThreadable(frameTime);
        } else {
            CPhysWorld::GetInstance()->TimeStepThreadable(frameTime);
            if (IsUpdating(EEngineUpdateFlags_AI))
                UpdateAIEngine(frameTime);
            else if (IsUpdating(EEngineUpdateFlags_AI_Paused))
                UpdateAIEngine_Paused();
        }
    }
    CPhysWorld::GetInstance()->PostTimeStep();
}

// 18083CD90  code/engine/engine.cpp:2974
void CEngine::UpdateAI() {
    if (IsUpdating(EEngineUpdateFlags_AI))
        UpdateAIEngine(CTimer::GetInstance()->GetFrameGameTime());
    else if (IsUpdating(EEngineUpdateFlags_AI_Paused))
        UpdateAIEngine_Paused();
}

// 18083BEC0  code/engine/engine.cpp:2990
void CEngine::UpdateAIEngine(float frameGameTime) {
    const bool wasInAIUpdate = CEntitySystem::GetInstance()->m_isInAIUpdate;
    CEntitySystem::GetInstance()->m_isInAIUpdate = true;
    IAIEngine::GetInstance()->Update(frameGameTime);
    CEntitySystem::GetInstance()->m_isInAIUpdate = wasInAIUpdate;
}

// 18083BF00  code/engine/engine.cpp:2998
void CEngine::UpdateAIEngine_Paused() {
    const bool wasInAIUpdate = CEntitySystem::GetInstance()->m_isInAIUpdate;
    CEntitySystem::GetInstance()->m_isInAIUpdate = true;
    IAIEngine::GetInstance()->Update_Paused();
    CEntitySystem::GetInstance()->m_isInAIUpdate = wasInAIUpdate;
}

// 1808504C0  code/engine/engine.cpp:3006
void CEngine::UpdatePostPhys_Step1() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    if (IsUpdating(EEngineUpdateFlags_Physics))
        CPhysWorld::GetInstance()->TimeStepEnd(frameTime);
    m_physWorldListener.Update(frameTime);
    CTriggerManager::GetInstance()->PostPhysicUpdate();
    CDuniaTreePhysMgr::GetInstance()->PostPhysUpdate();
    CDuniaTreeFxMgr::GetInstance()->PostPhysUpdate();
}

// 18083CE00  code/engine/engine.cpp:3030
void CEngine::UpdatePostPhys_Entity() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    CEntitySystem::GetInstance()->Update(frameTime, EEntityUpdateStep_PostPhysics);
    CEntitySystem::GetInstance()->DestroyCondemnedEntities(false);
    CWorld::GetInstance()->UpdateSynchSector();
}

// 18084D030  code/engine/engine.cpp:3048
void CEngine::UpdatePostPhys_Step2() {
    const float frameTime = CTimer::GetInstance()->GetFrameGameTime();
    if (IsUpdating(EEngineUpdateFlags_EntitySystem))
        RTcManager::RTManager->AdvanceTime(frameTime, m_updateFlags);
    if (IsUpdating(EEngineUpdateFlags_3DEngine)) {
        const int entitySector = CWorld::GetInstance()->m_sectorSize;
        C3DEngine::GetInstance()->SetPlayerEntityLoadingRingRadius(
            (float)(CWorld::GetInstance()->GetPlayerEntityLoadingRingRadius() * entitySector));
        const int terrainSector = CWorld::GetInstance()->m_sectorSize;
        C3DEngine::GetInstance()->SetPlayerTerrainLoadingRingRadius(
            (float)(CWorld::GetInstance()->GetPlayerTerrainLoadingRingRadius() * terrainSector));
        C3DEngine::GetInstance()->Update(frameTime, m_updateFlags);
    }
    if (IsUpdating(EEngineUpdateFlags_Gsf))
        CGSFPlugin::GetInstance()->Update(frameTime, 1);
    if (IsUpdating(EEngineUpdateFlags_CinemaSystem) || IsUpdating(EEngineUpdateFlags_PostFXSystem))
        CSequenceManager::GetInstance()->Update(frameTime, UF_PostPhysics_PostEntity);
    CCameraTracker::GetInstance()->Update();
    CDynamicEntityLimiter::GetInstance()->Update(EEntityUpdateFlags_PostPhysics);
    if (IsUpdating(EEngineUpdateFlags_AI)) {
        IAIEngine::GetInstance()->PostUpdate(frameTime);
        CEntityWindManager::GetInstance()->Update(frameTime);
    }
    if (!CEngineServicesConfig::GetInstance()->IsOutOfOrderUpdate())
        GetSoundSystem()->Update(frameTime, CBufferFrameID::Get3DFrameID() + 1, false);
    if (IsUpdating(EEngineUpdateFlags_3DEngine))
        CDecalManager::GetInstance()->Update();
    if (IsUpdating(EEngineUpdateFlags_Game))
        CSubtitleManager::GetInstance()->Update(frameTime);
    if (CCommandRequestManager::GetInstance())
        CCommandRequestManager::GetInstance()->Update();
    if (CCommandManager::GetInstance())
        CCommandManager::GetInstance()->Update(frameTime * 1000.0f);
    CGameModeManager::GetInstance()->PostUpdate(frameTime);
    OnlinePostUpdate();
    CUiManager::GetInstance()->Render();
    if (IsUpdating(EEngineUpdateFlags_EntitySystem))
        RTcManager::RTManager->PostUpdate(frameTime, m_updateFlags);
    if (frameTime > 0.0f && IsUpdating(EEngineUpdateFlags_3DEngine))
        CParticlesSystemMgr::GetInstance()->FinalizeUpdate();
    CArchetypeLoader::GetInstance()->Update();
    CMotionClothManager::GetInstance()->Update(frameTime);
    CBufferFrameID::Increment3DFrameID();
    CMotionClothManager::EndProfile();
}

// 18083CE50  code/engine/engine.cpp:3339
void CEngine::OnlinePostUpdate() {
    if (IsUpdating(EEngineUpdateFlags_OnlineEngine)) {
        if (CStormCore* storm = CStormCore::GetInstance()) {
            if (CEngineServices::GetInstance()->IsEditorMode()) {
                storm->MainUpdate();
                storm->NetworkUpdate(storm::Core::SingleUpdate);
            } else {
                if (m_kickNetworkThreadThisFrame)
                    storm->NetworkThread_WaitForDoneEvent();
                storm->MainUpdate();
                if (m_kickNetworkThreadThisFrame)
                    storm->NetworkThread_Update(storm::Core::PostMainUpdate);
            }
        }
    }
    if (IsUpdating(EEngineUpdateFlags_Session)) {
        const float milliseconds = CTimer::GetInstance()->GetFrameSysTime() * 1000.0f;
        CSessionManager::GetInstance()->Update(milliseconds);
        COnlineServicesManager::GetInstance()->Update(milliseconds);
    }
}

// 18083BF40  code/engine/engine.cpp:3458
void CEngine::Render() {
    if (SceneRendererFacade::HasRenderer())
        SceneRendererFacade::Render();
}
