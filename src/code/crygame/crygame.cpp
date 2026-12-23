// The frame loop of code/crygame/crygame.cpp. Start-up, worlds, menus, LoadingUpdate (181450160) and UpdateSpeed
// (1814741D0) aren't here yet.
#include "code/crygame/crygame.h"
#include "code/engine/engine.h"
#include "code/engineservices/engineservices.h"
#include "code/engineservices/timer/timer.h"
#include "code/graphicsrenderer/renderer/scenerendererfacade.h"

bool PumpSystemMessagesNative(bool repostQuit);

// The systems a frame updates, each only as far as it is used here.
class HackManager {
    FC4_SINGLETON(HackManager)
    void Update();
};
enum CPerfProfilerCaptureType {
    CPerfProfiler_Gpu,
    CPerfProfiler_Game,
    CPerfProfiler_Memory = 3,
    CPerfProfiler_EventSingleFrame,
    CPerfProfiler_EventMultiFrame,
};
class CPerfProfiler {  // empty in this build
    FC4_SINGLETON(CPerfProfiler)
    void Capture(CPerfProfilerCaptureType type);
    void CaptureEnd(CPerfProfilerCaptureType type);
    void Flush(bool unk_0, int unk_1);
};
class CMemMng {
public:
    static void NewFrame(uint32 unk_0);
};
class CFCXBenchmarkModeHelpers {
public:
    FC4_EXTERN_MEMBER bool m_aiEnabled;
};
class CFCXBenchmarkModePlayback {
public:
    static __forceinline bool IsRecording() { return m_recording; }
    static void ToggleRecording();

protected:
    FC4_EXTERN_MEMBER bool m_recording;
};
class CSaveGameScheduler {
    FC4_SINGLETON(CSaveGameScheduler)
    void Update();
};
class CGamerProfileManager {
public:
    static CGamerProfileManager* GetInstance();
    virtual void Update();
};
class CNomadNotificationManager {
    FC4_SINGLETON(CNomadNotificationManager)
    virtual void Update();
};
class CAccountManager {
    FC4_SINGLETON(CAccountManager)
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    FC4_TEN_VIRTUALS(unk_2)
    FC4_TEN_VIRTUALS(unk_3)
    FC4_TEN_VIRTUALS(unk_4)
    FC4_TEN_VIRTUALS(unk_5)
    FC4_TEN_VIRTUALS(unk_6)
    virtual void Update(float frameTime);  // slot 70
};
class CCloudDataManager {
    FC4_SINGLETON(CCloudDataManager)
    void Update(float frameTime);
};
class CFCXOnlineManager {
    FC4_SINGLETON(CFCXOnlineManager)
    void Update(float frameTime);
};
class CLoadingScreenManager {
    FC4_SINGLETON(CLoadingScreenManager)
    virtual ~CLoadingScreenManager();
    virtual void Display();
    virtual void Hide();
    virtual void Update(float frameTime);
};
class CIdentificationManager {
    FC4_SINGLETON(CIdentificationManager)
    void Update(float frameTime);
};
class CSteamClient {
    FC4_SINGLETON(CSteamClient)
    static bool IsSteamVersion();
    void Update(float frameTime);
};
enum EEntityUpdateFlags { EEntityUpdateFlags_All = 3 };
class CCameraComponent {
public:
    FC4_TEN_VIRTUALS(unk_0)
    FC4_TEN_VIRTUALS(unk_1)
    FC4_TEN_VIRTUALS(unk_2)
    virtual void unk_30();
    virtual void Update(float frameTime, EEntityUpdateFlags flags);  // slot 31
};
class CTerminalCameraMonitor {
public:
    CCameraComponent* GetCamera();
};
class CTerminal {
public:
    virtual ~CTerminal();
    virtual void Update(unsigned int updateFlags);
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual CTerminalCameraMonitor& GetTerminalCameraMonitor();
};
class CTerminalManager {
    FC4_SINGLETON(CTerminalManager)
    void Update(uint32 updateFlags);
    __forceinline CTerminal* GetFirstTerminal() { return m_terminals.Size() == 0 ? nullptr : m_terminals[0]; }  // our name

    void* unk_00;
    ndVector<CTerminal*> m_terminals;
};
class CPhysWorld {
    FC4_SINGLETON(CPhysWorld)
    void SetIsInMultithreadedStep(bool multithreaded);
    void GarbageCollect();
    void PostPhysTick();
};
class IGameModeManager {
    FC4_SINGLETON(IGameModeManager)
    virtual ~IGameModeManager();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual void SetIsInEditor(bool isInEditor);
    virtual bool GetIsInEditor() const;
    virtual void unk_38();
    virtual int GetEditorState();
};
class CEntityProxy {
public:
    __forceinline void AddRef() { ++m_refCount; }
    __forceinline void Release() {
        if (--m_refCount == 0)
            Delete();
    }

    void* unk_00;
    int m_refCount;
    void* m_entity;

private:
    void Delete();
};
template <class T> class TEntityHandle {
public:
    __forceinline TEntityHandle(const TEntityHandle& other) : m_proxy(other.m_proxy) { m_proxy->AddRef(); }
    __forceinline ~TEntityHandle() { m_proxy->Release(); }
    __forceinline T* Get() const { return static_cast<T*>(m_proxy->m_entity); }

private:
    CEntityProxy* m_proxy;
};
class CBulletTracerManager {
public:
    static __forceinline TEntityHandle<CBulletTracerManager> GetInstance() { return ms_instance; }
    static __forceinline bool HasInstance() { return GetInstance().Get() != nullptr; }  // our name
    void UpdateBulletTraces(float frameTime);

private:
    FC4_EXTERN_MEMBER TEntityHandle<CBulletTracerManager> ms_instance;
};
class CCinemaPostFx {
    FC4_SINGLETON(CCinemaPostFx)
    void Update();
};
class CFCXVideoPlayer {
    FC4_SINGLETON(CFCXVideoPlayer)
    void Update(float frameTime);
};
class CFCXPhoneCallManager {
    FC4_SINGLETON(CFCXPhoneCallManager)
    void Update(float frameTime);
};
class CBaseMapObjectiveMarkerManager {
    FC4_SINGLETON(CBaseMapObjectiveMarkerManager)
    virtual ~CBaseMapObjectiveMarkerManager();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void Update();
};
class IStaticBreakableManager {
    FC4_SINGLETON(IStaticBreakableManager)
    virtual ~IStaticBreakableManager();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual void Update(float frameTime);
};
class CFCXOffscreenRenderManager {
    FC4_SINGLETON(CFCXOffscreenRenderManager)
    void Update();
};
class CLightAndFXManager {
    FC4_SINGLETON(CLightAndFXManager)
    void Update(float frameTime);
};
class CSessionManager {
    FC4_SINGLETON(CSessionManager)
    void Update(float milliseconds);
};
class COnlineServicesManager {
    FC4_SINGLETON(COnlineServicesManager)
    void Update(float milliseconds);

    unsigned char unk_00[0x10];
    bool m_isUpdatedElsewhere;  // our name
};
class CNetGameControllerManager {
    FC4_SINGLETON(CNetGameControllerManager)
    void Update(float milliseconds);
};

// 181480740  code/crygame/crygame.cpp:1567
bool CXGame::Run(bool& bRelaunch) {
    m_quit = false;
    m_running = true;
    while (CheckResumeUpdate()) {
        typedef CSimpleCallback<void()> Callback;
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::SimpleProcessMessages), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::PreUpdateEngine), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Step1), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Entity), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Step2), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPhys), Nomad::TaskType_PhysicTask);
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngAI), Nomad::TaskType_AITask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Step1), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Entity), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Step2), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::PostUpdateEngine), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(CEngine::GetInstance(), &CEngine::Render), Nomad::TaskType_EngineTask);
        m_sync.InsertSync();
        ShearsExec(m_sync, Callback(GetInstance(), &CXGame::PostRenderEngine), Nomad::TaskType_EngineTask);
        m_sync.WaitTasksDone(Gear::Shears::LTSync::kWaitForAll, 0, Gear::Shears::LTSync::NoFiberWait);
    }
    bRelaunch = false;
    return true;
}

// 181481080  code/crygame/crygame.cpp:1667
void CXGame::Update() {
    PreUpdateEngine();
    if (m_stepFrame) {
        UpdateEngPrePhys_Step1();
        UpdateEngPrePhys_Entity();
        UpdateEngPrePhys_Step2();
        ShearsExec(m_sync2, CSimpleCallback<void()>(GetInstance(), &CXGame::UpdateEngAI), Nomad::TaskType_AITask);
        UpdateEngPhys();
        m_sync2.WaitTasksDone(Gear::Shears::LTSync::kWaitForAll, 0,
                              CEngineServices::GetInstance()->IsShearsThread() ? Gear::Shears::LTSync::UseFiberWait
                                                                               : Gear::Shears::LTSync::NoFiberWait);
        UpdateEngPostPhys_Step1();
        UpdateEngPostPhys_Entity();
        UpdateEngPostPhys_Step2();
    }
    PostUpdateEngine();
    CEngine::GetInstance()->Render();
    PostRenderEngine();
}

// 181479C70  code/crygame/crygame.cpp:1749
void CXGame::PreUpdateEngine() {
    HackManager::GetInstance()->Update();
    m_stepFrame = true;

    CPerfProfiler::GetInstance()->Capture(CPerfProfiler_Memory);
    CPerfProfiler::GetInstance()->Capture(CPerfProfiler_Game);
    CPerfProfiler::GetInstance()->Capture(CPerfProfiler_Gpu);
    CPerfProfiler::GetInstance()->Capture(CPerfProfiler_EventSingleFrame);
    CPerfProfiler::GetInstance()->Capture(CPerfProfiler_EventMultiFrame);
    CPerfProfiler::GetInstance()->Flush(false, 50);
    CMemMng::NewFrame(0x2000);

    m_engineUpdateFlags = EEngineUpdateFlags_All;
    if (!CFCXBenchmarkModeHelpers::m_aiEnabled)
        m_engineUpdateFlags = EEngineUpdateFlags_All & ~(EEngineUpdateFlags_AI | EEngineUpdateFlags_AI_Paused);
    CGame::Update(CTimer::GetInstance()->GetFrameSysTime(), m_engineUpdateFlags);
    CSaveGameScheduler::GetInstance()->Update();
    if (CTimer::GetInstance()->IsGamePaused()) {
        m_engineUpdateFlags = EEngineUpdateFlags_AI_Paused | EEngineUpdateFlags_Input | EEngineUpdateFlags_OnlineEngine |
                              EEngineUpdateFlags_Session | EEngineUpdateFlags_Game | EEngineUpdateFlags_SoundSystem |
                              EEngineUpdateFlags_PostFXSystem | EEngineUpdateFlags_Console | EEngineUpdateFlags_3DEngine;
        if (CFCXBenchmarkModePlayback::IsRecording())
            CFCXBenchmarkModePlayback::ToggleRecording();
    } else {
        m_engineUpdateFlags &= ~EEngineUpdateFlags_AI_Paused;
    }

    UpdateSpeed();
    CGamerProfileManager::GetInstance()->Update();
    CNomadNotificationManager::GetInstance()->Update();
    CAccountManager::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());
    CCloudDataManager::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());
    CFCXOnlineManager::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());
    CLoadingScreenManager::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());
    CIdentificationManager::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());
    if (CSteamClient::IsSteamVersion() && CSteamClient::GetInstance())
        CSteamClient::GetInstance()->Update(CTimer::GetInstance()->GetFrameSysTime());

    if (m_stepFrame) {
        CTimer::GetInstance()->SetGamePausedByCheat(false);
    } else {
        CTimer::GetInstance()->SetGamePausedByCheat(true);
        CEngineServices::GetInstance()->Update(false);
        CTerminalManager::GetInstance()->Update(m_engineUpdateFlags);
        CTerminal* terminal = CTerminalManager::GetInstance()->GetFirstTerminal();
        if (CCameraComponent* camera = terminal->GetTerminalCameraMonitor().GetCamera())
            camera->Update(CTimer::GetInstance()->GetFrameSysTime(), EEntityUpdateFlags_All);
    }
    CEngine::GetInstance()->OnlinePreUpdate();
}

// 18143B420
bool CXGame::CheckResumeUpdate() { return m_running && !m_quit; }

// 18143B440  code/crygame/crygame.cpp:2035
void CXGame::UpdateEngPrePhys_Step1() { CEngine::GetInstance()->UpdatePrePhys_Step1(m_engineUpdateFlags); }

// 18143B460  code/crygame/crygame.cpp:2043
void CXGame::UpdateEngPrePhys_Entity() {
    if (m_engineUpdateFlags & EEngineUpdateFlags_EntitySystem)
        CEngine::GetInstance()->UpdatePrePhys_Entity();
}

// 18143B480  code/crygame/crygame.cpp:2054
void CXGame::UpdateEngPrePhys_Step2() {
    CEngine::GetInstance()->UpdatePrePhys_Step2();
    CPhysWorld::GetInstance()->SetIsInMultithreadedStep(true);
}

// 18143B4B0  code/crygame/crygame.cpp:2063
void CXGame::UpdateEngPhys() {
    if (m_engineUpdateFlags & EEngineUpdateFlags_Physics)
        CEngine::GetInstance()->UpdatePhys();
    else
        CPhysWorld::GetInstance()->GarbageCollect();
}

// 18143B4E0  code/crygame/crygame.cpp:2075
void CXGame::UpdateEngAI() { CEngine::GetInstance()->UpdateAI(); }

// 18143B4F0  code/crygame/crygame.cpp:2081
void CXGame::UpdateEngPostPhys_Step1() {
    CPhysWorld::GetInstance()->SetIsInMultithreadedStep(false);
    CEngine::GetInstance()->UpdatePostPhys_Step1();
    CPhysWorld::GetInstance()->PostPhysTick();
}

// 18143B520  code/crygame/crygame.cpp:2090
void CXGame::UpdateEngPostPhys_Entity() {
    if (m_engineUpdateFlags & EEngineUpdateFlags_EntitySystem)
        CEngine::GetInstance()->UpdatePostPhys_Entity();
    UpdatePostPhysics();
}

// 18143E690  code/crygame/crygame.cpp:2101
void CXGame::UpdateEngPostPhys_Step2() {
    if (CBulletTracerManager::HasInstance())
        CBulletTracerManager::GetInstance().Get()->UpdateBulletTraces(CTimer::GetInstance()->GetFrameGameTime());
    CEngine::GetInstance()->UpdatePostPhys_Step2();
}

// 181479EE0  code/crygame/crygame.cpp:2114
void CXGame::PostUpdateEngine() {
    const float frameTime = CTimer::GetInstance()->GetFrameSysTime();
    IGameModeManager::GetInstance()->GetEditorState();
    CCinemaPostFx::GetInstance()->Update();
    CFCXVideoPlayer::GetInstance()->Update(frameTime);
    CFCXPhoneCallManager::GetInstance()->Update(frameTime);
    CEngine::GetInstance()->PostUpdate();
    CBaseMapObjectiveMarkerManager::GetInstance()->Update();
    IStaticBreakableManager::GetInstance()->Update(frameTime);
    CFCXOffscreenRenderManager::GetInstance()->Update();
    CLightAndFXManager::GetInstance()->Update(frameTime);
}

// 18143B550  code/crygame/crygame.cpp:2179
void CXGame::PostRenderEngine() {
    CPerfProfiler::GetInstance()->CaptureEnd(CPerfProfiler_Gpu);
    CPerfProfiler::GetInstance()->CaptureEnd(CPerfProfiler_Game);
    CPerfProfiler::GetInstance()->CaptureEnd(CPerfProfiler_EventSingleFrame);
}

// 18143B590  code/crygame/crygame.cpp:2234
void CXGame::LoadingUpdateNetworkPump(float) {
    if (!IGameModeManager::GetInstance()->GetIsInEditor() && !COnlineServicesManager::GetInstance()->m_isUpdatedElsewhere) {
        CSessionManager::GetInstance()->Update(0.0f);
        COnlineServicesManager::GetInstance()->Update(0.0f);
        CNetGameControllerManager::GetInstance()->Update(0.0f);
    }
}

// 18143B5F0  code/crygame/crygame.cpp:2255
void CXGame::ProcessMessages(bool repostQuit, bool blockRenderThread) {
    if (blockRenderThread)
        SceneRendererFacade::BlockRenderThread(true);
    m_running &= !PumpSystemMessagesNative(repostQuit);
    if (blockRenderThread)
        SceneRendererFacade::BlockRenderThread(false);
}

// 18143B650
void CXGame::SimpleProcessMessages() { m_running &= !PumpSystemMessagesNative(false); }
