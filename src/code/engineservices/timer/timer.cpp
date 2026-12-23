#include "code/engineservices/timer/timer.h"
#include "code/core/basic/timer.h"
#include "code/core/mem/memmng.h"

FC4_CRT float fmodf(float x, float y);
inline void* operator new(uint64, void* at) { return at; }

namespace Gear {
namespace System {
void Sleep(uint32 milliseconds);
}
}  // namespace Gear

// Console variables on Xbox 360, constants in this build. gfx_LockFrameRate being 0 clears m_bLockedFrameRate at the
// start of every Update, so LockFrameRate has no effect: the locked branch is in the original's code but never runs.
static const int gfx_LockFrameRate = 0;
static const float debug_GlobalTimeScale = 1.0f;
static const int autolockframerate = 1;
static const float autolockframerate_epsilon = 0.0f;

FC4_STATIC(double, kMaxCatchupAccumulator) = 10.0;

static __forceinline float Roundf(float value, float unit) {
    value = value > 0.0f ? value + 0.5f : value - 0.5f;
    return value - fmodf(value, unit);
}

// 1800E54D0  code/engineservices/timer/timer.h:13 (from the header's singleton macro)
CTimer* CTimer::CreateInstance() { return ms_instance = new (CMemMng::NMalloc(sizeof(CTimer), 0)) CTimer; }

// inlined, code/engineservices/timer/timer.cpp:24. m_BaseTime, m_LastTime and the function pointer wait for Init.
CTimer::CTimer()
    : m_ulFrameCounter(0), m_ulFrameGameCounter(0), m_pfnUpdate(nullptr), m_BaseTime(0.0), m_LastTime(0.0),
      m_CurrentTime(0.0), m_CurrentTimeNoPauseTime(0.0), m_CurrentTimeNoPauseNoSlowmo(0.0), m_FrameTime(1.0 / 30.0),
      m_FrameTimeNoSlowmo(1.0 / 30.0), m_gamePaused(false), m_gamePausedByCheat(false), m_slowmoFactor(1.0),
      m_maxDeltaTime(0.1), m_enableCatchupAccumulation(false), m_catchUpAccumulator(0.0), m_bLockedFrameRate(false),
      m_iVirtualFrameRate(30), m_iRealFrameRate(30), m_syncedGameTime(0.0), m_realFrameTime(1.0 / 30.0),
      m_playTime(0.0) {}

// 1800E4350  code/engineservices/timer/timer.cpp:105
float CTimer::GetFrameRate() const {
    float frameTime = (float)m_FrameTime;
    return frameTime > 0.0f ? 1.0f / frameTime : 0.0f;
}

// 1800E4370  code/engineservices/timer/timer.cpp:129
void CTimer::Update() {
    ++m_ulFrameCounter;

    bool unlocked = false;
    if (gfx_LockFrameRate > 0) {
        m_iRealFrameRate = gfx_LockFrameRate;
        m_iVirtualFrameRate = gfx_LockFrameRate;
        m_bLockedFrameRate = true;
    } else if (m_bLockedFrameRate) {
        m_bLockedFrameRate = false;
        m_catchUpAccumulator = 0.0;
        unlocked = true;
    }

    if (m_bLockedFrameRate) {
        double frameTime = 1.0 / m_iVirtualFrameRate;
        m_LastTime = m_CurrentTime;
        m_FrameTime = frameTime;
        m_FrameTimeNoSlowmo = frameTime;
        m_realFrameTime = frameTime;
        m_CurrentTime += frameTime;
        if ((float)m_iRealFrameRate > 0.0f) {
            while (1.0 / m_iRealFrameRate -
                       CHighPerfTimer::GetDeltaInSeconds(m_iLockedFrameRateLastTime, CHighPerfTimer::GetTimeValue()) >
                   0.0) {
            }
        }
        m_iLockedFrameRateLastTime = CHighPerfTimer::GetTimeValue();
    } else {
        double currentTime = m_pfnUpdate() - m_BaseTime;
        while (currentTime == m_LastTime) {
            Gear::System::Sleep(1);
            currentTime = m_pfnUpdate() - m_BaseTime;
        }

        const double realDeltaTime = currentTime - m_LastTime;
        double deltaTime = realDeltaTime < m_maxDeltaTime ? realDeltaTime : m_maxDeltaTime;

        if (m_enableCatchupAccumulation) {
            if (!unlocked && deltaTime == m_maxDeltaTime) {
                double accumulated = realDeltaTime - m_maxDeltaTime + m_catchUpAccumulator;
                m_catchUpAccumulator = accumulated < kMaxCatchupAccumulator ? accumulated : kMaxCatchupAccumulator;
            } else if (m_catchUpAccumulator != 0.0) {
                double room = m_maxDeltaTime - realDeltaTime;
                double catchUp = m_catchUpAccumulator < room ? m_catchUpAccumulator : room;
                deltaTime += catchUp;
                m_catchUpAccumulator -= catchUp;
            }
        }
        m_LastTime = currentTime;

        // The nearest whole number of 60 Hz frames, at least one
        float stepCount = Roundf((float)deltaTime * 59.999996f, 1.0f);
        if (!(stepCount > 1.0f))
            stepCount = 1.0f;
        const double stepDeltaTime = stepCount * (1.0f / 60.0f);
        if (autolockframerate && __builtin_fabs(deltaTime - stepDeltaTime) <= autolockframerate_epsilon) {
            m_FrameTimeNoSlowmo = stepDeltaTime;
            m_FrameTime = stepDeltaTime * m_slowmoFactor * debug_GlobalTimeScale;
            m_realFrameTime = m_FrameTime;
        } else {
            m_FrameTimeNoSlowmo = deltaTime;
            m_FrameTime = m_slowmoFactor * deltaTime * debug_GlobalTimeScale;
            m_realFrameTime = m_slowmoFactor * realDeltaTime * debug_GlobalTimeScale;
        }
        m_CurrentTime += m_FrameTime;
    }

    if (!m_gamePaused && !m_gamePausedByCheat) {
        ++m_ulFrameGameCounter;
        m_CurrentTimeNoPauseTime += m_FrameTime;
        m_CurrentTimeNoPauseNoSlowmo += m_FrameTimeNoSlowmo;
        m_syncedGameTime += m_realFrameTime;
        m_playTime += m_FrameTime;
    }
}

// 1800DFB80  code/engineservices/timer/timer.cpp:278
float CTimer::GetFrameGameTime() const { return m_gamePaused || m_gamePausedByCheat ? 0.0f : (float)m_FrameTime; }

// 1800DFBB0  code/engineservices/timer/timer.cpp:312
void CTimer::LockFrameRate(uint32 virtualFrameRate, uint32 realFrameRate) {
    m_bLockedFrameRate = true;
    m_iVirtualFrameRate = virtualFrameRate;
    m_iRealFrameRate = realFrameRate;
}

// 1800E4680  code/engineservices/timer/timer.cpp:325
void CTimer::UnlockFrameRate() {
    m_bLockedFrameRate = false;
    m_LastTime = m_pfnUpdate() - m_BaseTime;
    m_catchUpAccumulator = 0.0;
}

// 1800DFBD0  code/engineservices/timer/timer.cpp:332
void CTimer::SetSyncedGameTime(float syncedGameTime) {
    Reset();
    m_syncedGameTime = syncedGameTime;
    m_CurrentTimeNoPauseTime = syncedGameTime;
}

// 18027E0B0  code/engineservices/timer/timer.cpp:339
void CTimer::ResetCatchupAccumulation() { m_catchUpAccumulator = 0.0; }

// 1800DFC30  code/engineservices/timer/timer.cpp:344
void CTimer::EnableCatchupAccumulation(bool enable) {
    m_enableCatchupAccumulation = enable;
    m_catchUpAccumulator = 0.0;
}
