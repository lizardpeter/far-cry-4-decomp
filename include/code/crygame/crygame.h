// CXGame: the game's main loop. Run gives each step of a frame to the scheduler; Update does the same steps on the
// calling thread.
#pragma once
#include "code/core/basic/singleton.h"
#include "code/core/thread/shearsexec.h"

class CGame {
    FC4_SINGLETON(CGame)
    virtual void Update(float frameTime, int& updateFlags);

protected:
    void UpdatePostPhysics();
};

class CXGame : public CGame {
public:
    static __forceinline CXGame* GetInstance() { return static_cast<CXGame*>(ms_instance); }

    bool Run(bool& bRelaunch);
    bool CheckResumeUpdate();
    void ProcessMessages(bool repostQuit, bool blockRenderThread);  // our names for the parameters
    void SimpleProcessMessages();

    using CGame::Update;
    virtual void Update();
    void PreUpdateEngine();
    void UpdateEngPrePhys_Step1();
    void UpdateEngPrePhys_Entity();
    void UpdateEngPrePhys_Step2();
    void UpdateEngPhys();
    void UpdateEngAI();
    void UpdateEngPostPhys_Step1();
    void UpdateEngPostPhys_Entity();
    void UpdateEngPostPhys_Step2();
    void PostUpdateEngine();
    void PostRenderEngine();
    void LoadingUpdateNetworkPump(float frameTime);

private:
    void UpdateSpeed();

    friend struct CXGameLayout;
    unsigned char unk_008[0xF4];
    bool m_quit;
    bool m_running;
    bool m_initialized;
    bool m_stepFrame;
    unsigned char unk_100[8];
    void* m_messagePumpCB[2];  // CSimpleCallback2<void, bool, bool>
    int m_engineUpdateFlags;   // EEngineUpdateFlags
    bool m_quitToStartScreenAfterLoad;
    Gear::Shears::LTSync m_sync;   // Run's steps
    Gear::Shears::LTSync m_sync2;  // the AI beside the physics, in Update
};
struct CXGameLayout {
    FC4_OFFSET(CXGame, m_quit, 0xFC);
    FC4_OFFSET(CXGame, m_engineUpdateFlags, 0x118);
    FC4_OFFSET(CXGame, m_sync, 0x120);
    FC4_OFFSET(CXGame, m_sync2, 0x148);
};
