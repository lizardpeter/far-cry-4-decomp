#include "code/crygame/crygame.h"
#include "code/engine/engine.h"
#include "code/graphicsrenderer/renderer/scenerendererfacade.h"
#include "tick/tick.h"

// What the frame does beside the game's own steps, on the engine's thread as they are.
static struct FrameSteps {
    int due;
    bool hasTicks;

    void Begin() { hasTicks = Ticks::BeginFrame(due); }
    void BeginTick() { Ticks::Begin(); }
    void EndTick() { Ticks::End(); }
    void Show() { Ticks::Show(); }
} s_frame;

// P0167. 181480740
// One frame: the updates that are due, each the original's steps in the original's order, and the picture. The original does one
// update a frame, as long as the last frame was.
bool CXGame::Run(bool& bRelaunch) {
    typedef CSimpleCallback<void()> Callback;
    const auto step = [this](Callback callback, Nomad::TaskType type = Nomad::TaskType_EngineTask) {
        ShearsExec(m_sync, callback, type);
        m_sync.InsertSync();
    };
    const auto finish = [this] {
        m_sync.WaitTasksDone(Gear::Shears::LTSync::kWaitForAll, 0, Gear::Shears::LTSync::NoFiberWait);
    };
    m_quit = false;
    m_running = true;
    while (CheckResumeUpdate()) {
        step(Callback(&s_frame, &FrameSteps::Begin));
        step(Callback(GetInstance(), &CXGame::SimpleProcessMessages));
        finish();
        for (int i = 0; i < s_frame.due && (i == 0 || CheckResumeUpdate()); ++i) {
            if (s_frame.hasTicks)
                step(Callback(&s_frame, &FrameSteps::BeginTick));
            step(Callback(GetInstance(), &CXGame::PreUpdateEngine));
            step(Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Step1));
            step(Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Entity));
            step(Callback(GetInstance(), &CXGame::UpdateEngPrePhys_Step2));
            ShearsExec(m_sync, Callback(GetInstance(), &CXGame::UpdateEngPhys), Nomad::TaskType_PhysicTask);
            step(Callback(GetInstance(), &CXGame::UpdateEngAI), Nomad::TaskType_AITask);
            step(Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Step1));
            step(Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Entity));
            step(Callback(GetInstance(), &CXGame::UpdateEngPostPhys_Step2));
            step(Callback(GetInstance(), &CXGame::PostUpdateEngine));
            if (s_frame.hasTicks)
                step(Callback(&s_frame, &FrameSteps::EndTick));
            finish();
        }
        if (s_frame.hasTicks)
            step(Callback(&s_frame, &FrameSteps::Show));
        step(Callback(CEngine::GetInstance(), &CEngine::Render));
        step(Callback(GetInstance(), &CXGame::PostRenderEngine));
        finish();
    }
    bRelaunch = false;
    return true;
}
