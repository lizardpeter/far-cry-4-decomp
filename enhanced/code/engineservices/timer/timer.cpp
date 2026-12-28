#include "code/engineservices/timer/timer.h"
#include "dev/commands.h"
#include "framepacing/framepacer.h"
#include "framepacing/framerate.h"
#include "input/moments.h"
#include "input/raw_input.h"
#include "runtime/enhanced.h"
#include "tick/tick.h"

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
//
// P0167. A tick stands for a time of the same length each, which ends at m_LastTime, behind the clock or at it. The input is
// seen up to there. Its frame has waited already (CXGame::Run).
void CTimer::Update() {
    const double tick = Ticks::IsRunning() ? Ticks::GetLength() : 0.0;
    if (tick == 0.0)
        WaitForFrameStart();
    RunDevCommands();

    ++m_ulFrameCounter;
    bool unlocked = false;
    if (m_bLockedFrameRate) {
        m_bLockedFrameRate = false;
        m_catchUpAccumulator = 0.0;
        unlocked = true;
    }

    double currentTime = tick > 0.0 ? m_LastTime + tick : GetCounterTime() - m_BaseTime;
    while (currentTime <= m_LastTime)  // not one count later yet
        currentTime = GetCounterTime() - m_BaseTime;

    const double realDeltaTime = currentTime - m_LastTime;
    double deltaTime = realDeltaTime < m_maxDeltaTime ? realDeltaTime : m_maxDeltaTime;
    if (tick > 0.0) {
        deltaTime = tick;  // exactly
    } else if (m_enableCatchupAccumulation) {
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
    RawInput::SeeUntil(tick > 0.0 ? s_timerVar.m_timerStart + (long long)(s_frameEnd / s_timerVar.m_secsPerTick)
                                  : RawInput::EVERYTHING);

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

// P0167. How many ticks have ended since the last one, and in `rest` how far the next has come, 0 to 1. Time that is too much for one
// frame is left out, as the clamp does, so that the game slows down rather than fall further and further behind; or, with
// catch-up on (cinematics), kept for the next frames.
int CTimer::TakeDueTicks(double tick, float& rest) {
    const double now = GetCounterTime() - m_BaseTime;
    double behind = now - m_LastTime;
    const double most = m_maxDeltaTime > tick ? m_maxDeltaTime : tick;
    const double kept = m_enableCatchupAccumulation ? most + kMaxCatchup : most;
    if (behind > kept) {
        m_LastTime = now - kept;
        behind = kept;
    }
    behind = behind > 0.0 ? behind : 0.0;
    int due = (int)(behind / tick + 1e-6);
    const int longest = (int)(most / tick + 1e-6);
    if (due > longest) {
        rest = 1.0f;
        return longest;
    }
    const double left = behind / tick - due;
    rest = left > 0.0 ? (float)left : 0.0f;
    return due;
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
