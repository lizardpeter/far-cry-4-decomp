// CEngine: the engine's part of a frame, in the steps CXGame runs.
#pragma once
#include "code/core/basic/singleton.h"
#include "code/core/containers/vector.h"

enum EEngineUpdateFlags {
    EEngineUpdateFlags_None = 0x0000,
    EEngineUpdateFlags_3DEngine = 0x0001,
    EEngineUpdateFlags_Console = 0x0002,
    EEngineUpdateFlags_Physics = 0x0004,
    EEngineUpdateFlags_AI = 0x0008,
    EEngineUpdateFlags_PostFXSystem = 0x0010,
    EEngineUpdateFlags_EntitySystem = 0x0020,
    EEngineUpdateFlags_SoundSystem = 0x0040,
    EEngineUpdateFlags_ScriptSystem = 0x0080,
    EEngineUpdateFlags_CinemaSystem = 0x0100,
    EEngineUpdateFlags_Game = 0x0200,
    EEngineUpdateFlags_Session = 0x0400,
    EEngineUpdateFlags_OnlineEngine = 0x0800,
    EEngineUpdateFlags_Input = 0x1000,
    EEngineUpdateFlags_Gsf = 0x2000,
    EEngineUpdateFlags_AI_Paused = 0x4000,
    EEngineUpdateFlags_All = 0xFFFF,
};

class CPhysWorldListener {
public:
    void Update(float frameTime);

private:
    void* unk_00;
    ndVector<void*> m_onMoveEntityVec;
    ndVector<void*> m_onOutOfWorldEntityVec;
};

class CEngine {
    FC4_SINGLETON(CEngine)
    void OnlinePreUpdate();
    void UpdatePrePhys_Step1(int updateFlags);
    void UpdatePrePhys_Entity();
    void UpdatePrePhys_Step2();
    void UpdatePhys();
    void UpdateAI();
    void UpdatePostPhys_Step1();
    void UpdatePostPhys_Entity();
    void UpdatePostPhys_Step2();
    void OnlinePostUpdate();
    void PostUpdate();  // empty in this build
    void Render();
    void CheckSystemEvent();  // empty in this build
    bool BloombergEnable();   // false in this build

private:
    void UpdateAIEngine(float frameGameTime);
    void UpdateAIEngine_Paused();
    __forceinline bool IsUpdating(int flags) const { return (m_updateFlags & flags) != 0; }  // our name

    friend struct CEngineLayout;
    unsigned char unk_000[0x58];
    int m_updateFlags;      // EEngineUpdateFlags of this frame
    int m_updateFlagsMask;  // those not ignored
    CPhysWorldListener m_physWorldListener;
    bool m_kickNetworkThreadThisFrame;
};
struct CEngineLayout {
    FC4_OFFSET(CEngine, m_updateFlags, 0x58);
    FC4_OFFSET(CEngine, m_physWorldListener, 0x60);
    FC4_OFFSET(CEngine, m_kickNetworkThreadThisFrame, 0x88);
};
