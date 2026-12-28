// CTimer: the game's clock. Update measures the frame; everything else reads what it stored.
#pragma once
#include "code/core/mem/dunianew.h"
#include "fc4.h"

class CTimer {
public:
    DUNIA_NEW
    static CTimer* CreateInstance();
    static __forceinline CTimer* GetInstance() { return ms_instance; }

    bool Init();
    void Update();

    __forceinline void SetMaxDeltaTime(double seconds) { m_maxDeltaTime = seconds; }  // our name
    __forceinline bool IsGamePaused() const { return m_gamePaused; }
    __forceinline bool IsGamePausedByCheat() const { return m_gamePausedByCheat; }
    __forceinline float GetSlowmoFactor() const { return (float)m_slowmoFactor; }  // our name
    __forceinline void SetGamePausedByCheat(bool paused) { m_gamePausedByCheat = paused; }

    // Frame times: "sys" runs on while the game is paused, "game" doesn't.
    __forceinline float GetFrameSysTime() const { return (float)m_FrameTime; }
    __forceinline float GetFrameSysTimeNoSlowmo() const { return (float)m_FrameTimeNoSlowmo; }
    __forceinline unsigned int GetFrameCounter() const { return m_ulFrameCounter; }  // our name
    __forceinline float GetGameTime() const { return (float)m_CurrentTimeNoPauseTime; }
    float GetFrameGameTime() const;
    float GetFrameRate() const;
    unsigned int GetElapsedTime(int& hours, int& minutes, int& seconds) const;

    void SetSyncedGameTime(float syncedGameTime);
    void ResetCatchupAccumulation();
    void EnableCatchupAccumulation(bool enable);
    void LockFrameRate(uint32 virtualFrameRate, uint32 realFrameRate);
    void UnlockFrameRate();

    int TakeDueTicks(double tick, float& rest);  // the enhanced build's: enhanced/tick/tick.h

protected:
    CTimer();
    virtual ~CTimer() {;}  // keep the vtable store

    FC4_EXTERN_MEMBER CTimer* ms_instance;

private:
    __forceinline void Reset() {
        m_BaseTime = m_pfnUpdate();
        m_LastTime = 0.0;
        m_CurrentTime = 0.0;
        m_FrameTime = 0.0;
        m_FrameTimeNoSlowmo = 0.0;
        m_enableCatchupAccumulation = false;
        m_catchUpAccumulator = 0.0;
        m_ulFrameCounter = 0;
        m_ulFrameGameCounter = 0;
    }

    friend struct CTimerLayout;
    unsigned int m_ulFrameCounter;
    unsigned int m_ulFrameGameCounter;  // frames that weren't paused
    float (*m_pfnUpdate)();             // seconds since Init
    double m_BaseTime;
    double m_LastTime;
    double m_SecsPerTick;
    double m_CurrentTime;
    double m_CurrentTimeNoPauseTime;
    double m_CurrentTimeNoPauseNoSlowmo;
    double m_FrameTime;          // clamped and scaled by m_slowmoFactor
    double m_FrameTimeNoSlowmo;  // clamped
    bool m_gamePaused;
    bool m_gamePausedByCheat;
    double m_slowmoFactor;
    double m_maxDeltaTime;
    bool m_enableCatchupAccumulation;
    double m_catchUpAccumulator;
    bool m_bLockedFrameRate;
    uint32 m_iVirtualFrameRate;  // what the game is told
    uint32 m_iRealFrameRate;     // what is waited for
    uint64 m_iLockedFrameRateLastTime;
    double m_syncedGameTime;
    double m_realFrameTime;  // scaled, not clamped
    double m_playTime;
};
FC4_SIZE(CTimer, 0xB0);
struct CTimerLayout {
    FC4_OFFSET(CTimer, m_pfnUpdate, 0x10);
    FC4_OFFSET(CTimer, m_FrameTime, 0x48);
    FC4_OFFSET(CTimer, m_slowmoFactor, 0x60);
    FC4_OFFSET(CTimer, m_bLockedFrameRate, 0x80);
    FC4_OFFSET(CTimer, m_playTime, 0xA8);
};
