#include "code/engineservices/timer/timer.h"
#include "dev/commands.h"
#include "framepacing/framepacer.h"
#include "framepacing/framerate.h"
#include "input/moments.h"
#include "runtime/enhanced.h"

struct STimerVar {  // as in timer_native.cpp
    long long m_timerCurrent;
    long long m_timerStart;
    double m_secsPerTick;
};
FC4_EXTERN_STATIC(STimerVar, s_timerVar);

static const double kMaxCatchup = 10.0;

// Seconds since CTimer::Init. m_pfnUpdate returns the same as a float.
static double ToCounterTime(long long ticks) { return (double)(ticks - s_timerVar.m_timerStart) * s_timerVar.m_secsPerTick; }
static double GetCounterTime() { return ToCounterTime(PerformanceTicks()); }

int g_thirtiethsOfFrame;
static double s_frameEnd, s_frameLength;  // of the time that this frame stands for: a counter time and seconds

// P0158
float GetShareOfFrame(long long ticks) {
    double share = s_frameLength > 0.0 ? 1.0 - (s_frameEnd - ToCounterTime(ticks)) / s_frameLength : 1.0;
    return share <= 0.0 ? 0.0f : share >= 1.0 ? 1.0f : (float)share;
}

// P0030 (B0005, B0006, B0104). 1800E4370
// The frame time is the difference of two readings of the 64-bit counter: as exact after days as after a second, where
// the original's float clock had steps of 1 ms after 4 hours and slept while it stood still. The frame begins here, at
// the pacer's time (P0031), and the input is read next. Clamp, catch-up and slow motion are the original's. Left out:
// the branch for a locked frame rate, which can't run in this build, and the snap to 60 Hz steps, which has no tolerance.
void CTimer::Update() {
    WaitForFrameStart();
    RunDevCommands();

    ++m_ulFrameCounter;
    bool unlocked = false;
    if (m_bLockedFrameRate) {
        m_bLockedFrameRate = false;
        m_catchUpAccumulator = 0.0;
        unlocked = true;
    }

    double currentTime = GetCounterTime() - m_BaseTime;
    while (currentTime <= m_LastTime)  // not one tick later yet
        currentTime = GetCounterTime() - m_BaseTime;

    const double realDeltaTime = currentTime - m_LastTime;
    double deltaTime = realDeltaTime < m_maxDeltaTime ? realDeltaTime : m_maxDeltaTime;
    if (m_enableCatchupAccumulation) {
        if (!unlocked && deltaTime == m_maxDeltaTime) {
            const double accumulated = realDeltaTime - m_maxDeltaTime + m_catchUpAccumulator;
            m_catchUpAccumulator = accumulated < kMaxCatchup ? accumulated : kMaxCatchup;
        } else if (m_catchUpAccumulator != 0.0) {
            const double room = m_maxDeltaTime - realDeltaTime;
            const double catchUp = m_catchUpAccumulator < room ? m_catchUpAccumulator : room;
            deltaTime += catchUp;
            m_catchUpAccumulator -= catchUp;
        }
    }
    m_LastTime = currentTime;
    s_frameEnd = currentTime + m_BaseTime;
    s_frameLength = realDeltaTime;

    m_FrameTimeNoSlowmo = deltaTime;
    m_FrameTime = m_slowmoFactor * deltaTime;
    m_realFrameTime = m_slowmoFactor * realDeltaTime;
    m_CurrentTime += m_FrameTime;
    static double s_thirtieths;  // since the last one that ended
    g_thirtiethsOfFrame = 0;
    if (!m_gamePaused && !m_gamePausedByCheat) {
        ++m_ulFrameGameCounter;
        s_thirtieths += m_FrameTime * 30.0;
        g_thirtiethsOfFrame = (int)(s_thirtieths + 1e-4);  // a frame at 30 fps is one, however it is rounded
        s_thirtieths -= g_thirtiethsOfFrame;
        m_CurrentTimeNoPauseTime += m_FrameTime;
        m_CurrentTimeNoPauseNoSlowmo += m_FrameTimeNoSlowmo;
        m_syncedGameTime += m_realFrameTime;
        m_playTime += m_FrameTime;
    }
}

// The two that set where the next frame counts from read the same clock. 1800E4680
void CTimer::UnlockFrameRate() {
    m_bLockedFrameRate = false;
    m_LastTime = GetCounterTime() - m_BaseTime;
    m_catchUpAccumulator = 0.0;
}

// 1800DFBD0
void CTimer::SetSyncedGameTime(float syncedGameTime) {
    Reset();
    m_BaseTime = GetCounterTime();
    m_syncedGameTime = syncedGameTime;
    m_CurrentTimeNoPauseTime = syncedGameTime;
}
