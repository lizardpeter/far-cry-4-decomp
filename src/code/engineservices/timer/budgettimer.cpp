#include "code/engineservices/timer/budgettimer.h"
#include "code/core/mem/memmng.h"
#include "external/gear/shears/control.h"

// Not here yet: the constructor and destructor (1800EBBD0, 1800E7FE0), PrivateDoExec (1800E9710), ExecOnFiber (1800EBDF0)
// and Update (1800EBF90).

// Console variables on Xbox 360. Periods are in milliseconds, times in seconds.
FC4_STATIC(const float, btm_maxSpeed) = 16.0f;
FC4_STATIC(float, btm_defaultPeriod) = 5.0f;
FC4_STATIC(float, btm_forcedPeriod) = -1.0f;
FC4_STATIC(float, btm_defaultCoolDown) = 4.0f;
FC4_STATIC(const float, btm_minPeriod) = 1.5f;
FC4_STATIC(const float, btm_minPeriodMult) = 2.0f;
FC4_STATIC(const float, btm_commandVelocity) = 0.5f;
FC4_STATIC(const float, btm_boostModePeriod) = 15.0f;

FC4_EXTERN float g_HACK_LoadingTimeSliceMult;

static __forceinline float Min(float a, float b) { return b < a ? b : a; }

// 1800EFF00  code/engineservices/timer/budgettimer.cpp:151
void CBudgetTimer::Initialize(bool enabled) { PushEnable(enabled); }

// 1800E9370  code/engineservices/timer/budgettimer.cpp:168
void CBudgetTimer::Pause() {
    if (IsEnabled()) {
        float time = m_timer->Stop();
        m_usedTime += time;
        m_remainingTime -= time;
        if (m_remainingTime < 0.0f)
            m_remainingTime = 0.0f;
    }
}

// 1800E93F0  code/engineservices/timer/budgettimer.cpp:181
bool CBudgetTimer::IsElapsed() const {
    if (!IsEnabled())
        return false;
    if (m_remainingTime <= 0.0f || m_timer->HasExpired())
        return true;
    m_timer->Stop();  // for a profiler event that isn't in this build
    return false;
}

// 1800EBD90  code/engineservices/timer/budgettimer.cpp:208
void CBudgetTimer::Reset() {
    ComputePeriod();
    m_maxPeriodSetup = btm_defaultPeriod * 0.001f;
    m_remainingTime = m_period;
    m_loadCost += (m_usedTime - m_loadCost) * 0.01f;
    m_usedTime = 0.0f;
}

// 1800E4270  code/engineservices/timer/budgettimer.cpp:241
float CBudgetTimer::GetCurrentLoadCost() { return Min(m_loadCost / m_maxPeriodSetup, 1.0f); }

// 1800E9460  code/engineservices/timer/budgettimer.cpp:256
void CBudgetTimer::ComputePeriod() {
    const uint64 now = CHighPerfTimer::GetTimeValue();
    const float deltaTime = CHighPerfTimer::GetDeltaInSeconds(m_timeSinceLastUpdate, now);
    m_timeSinceLastUpdate = now;

    // The faster the player moves, the more time loading gets
    const float speed = Min(m_speed, btm_maxSpeed);
    const float minPeriod = btm_minPeriod * 0.001f;
    float maxPeriod = m_usedTime > m_period ? minPeriod * btm_minPeriodMult : minPeriod;
    const float periodForSpeed = g_HACK_LoadingTimeSliceMult * m_maxPeriodSetup * speed * (1.0f / btm_maxSpeed);
    if (maxPeriod <= periodForSpeed)
        maxPeriod = periodForSpeed;

    // It goes up at once, and down when a while has passed
    if (maxPeriod < m_maxPeriodCommand) {
        m_coolDown += deltaTime;
        if (m_coolDownSetup == 0.0f)
            m_coolDownSetup = btm_defaultCoolDown * speed * (1.0f / btm_maxSpeed);
        if (m_coolDown > m_coolDownSetup)
            m_maxPeriodCommand = maxPeriod;
    } else {
        m_coolDown = 0.0f;
        m_coolDownSetup = 0.0f;
        m_maxPeriodCommand = maxPeriod;
    }

    const float velocity = deltaTime * (1.0f / btm_commandVelocity);
    m_maxPeriod += (m_maxPeriodCommand - m_maxPeriod) * Min(velocity, 1.0f);
    m_periodCommand = m_usedTime > m_period ? m_maxPeriod : minPeriod;
    m_period += (m_periodCommand - m_period) * Min(velocity, 1.0f);

    if (GetBoostPeriod())
        m_period = (float)(btm_boostModePeriod * 0.001);  // folded in double by the original compiler
    if (btm_forcedPeriod != -1.0f)
        m_period = btm_forcedPeriod;
}

// 1800E4290  code/engineservices/timer/budgettimer.cpp:358
bool CBudgetTimer::IsFiberExecuteInProgress() const { return m_task.IsExecuting(); }

// 1800E9620  code/engineservices/timer/budgettimer.cpp:365  The table of entity ids in use belongs to whoever is running:
// it is changed for the engine's before giving way, and back afterwards.
void CBudgetTimer::CheckTimerFromFiber() const {
    if (!m_onFiber || m_forceCompletion != ForceMode_None || !IsElapsed())
        return;
    const CEntityIdPatcher::IdsTable* idsTable = CEntityIdPatcher::GetIdsTable();
    if (m_restorIdPatchMap && m_backupIdPathMap != idsTable) {
        CEntityIdPatcher::RemoveIds(*idsTable);
        CEntityIdPatcher::AddIdsTable(*m_backupIdPathMap);
    }
    m_onFiber = false;
    CMemMng::SetFrameAllocatorForCurrentThread(true);
    Gear::Shears::Control::GetInstance().YieldToFiber(Gear::Shears::ShearsFunctorR<bool>(this, &CBudgetTimer::IsOnFiber));
    if (CEntityIdPatcher::GetIdsTable() != idsTable) {
        m_backupIdPathMap = CEntityIdPatcher::GetIdsTable();
        m_restorIdPatchMap = true;
        CEntityIdPatcher::RemoveIds(*m_backupIdPathMap);
        CEntityIdPatcher::AddIdsTable(*idsTable);
    }
}

// 1815A6C30
bool CBudgetTimer::IsOnFiber() const { return m_onFiber; }

// 1800E80A0  code/engineservices/timer/budgettimer.cpp:420
void CBudgetTimer::ResumeFiber() {
    m_onFiber = true;
    CMemMng::SetFrameAllocatorForCurrentThread(false);
    Gear::Shears::Control::GetInstance().YieldToFiber(
        Gear::Shears::ShearsFunctorR<bool>(this, &CBudgetTimer::FiberReturnToEngine));
    if (!m_task.IsExecuting()) {
        if (m_forceCompletion == ForceMode_All)
            while (m_queued.Size() != 0)
                Update();
        m_forceCompletion = ForceMode_None;
    }
}

// 1800E8140  code/engineservices/timer/budgettimer.cpp:443  False if the work isn't finished yet
bool CBudgetTimer::FiberExecute(const CSimpleCallback0<void>& func, const CSimpleCallback0<void>& postfunc) {
    m_func = func;
    m_postFunc = postfunc;
    m_task.Schedule();
    ResumeFiber();
    return !m_task.IsExecuting();
}

// 1800DFB50  code/engineservices/timer/budgettimer.cpp:459
bool CBudgetTimer::FiberReturnToEngine() { return !m_onFiber; }

// 1800ECDB0  code/engineservices/timer/budgettimer.cpp:504
void CBudgetTimer::ForceFiberCompletion(bool purgeQueue) {
    if (m_forceCompletion == ForceMode_None) {
        m_forceCompletion = purgeQueue ? ForceMode_All : ForceMode_One;
        if (!m_onFiber)
            Update();
    }
}

// 1800ECDE0  code/engineservices/timer/budgettimer.cpp:529
bool CBudgetTimer::ExecTimeSlicedOnFiber(const CSimpleCallback0<void>& func, bool enqueueIfOccupied,
                                         const CSimpleCallback0<void>& postfunc) {
    Scope scope;
    return ExecOnFiber(func, enqueueIfOccupied, postfunc);
}

// 1800EE2D0  code/engineservices/timer/budgettimer.cpp:721
CBudgetTimer::ScopeDisabler::ScopeDisabler() { ms_instance->PushEnable(false); }

// 1800E9920  code/engineservices/timer/budgettimer.cpp:729
CBudgetTimer::ScopeDisabler::~ScopeDisabler() { ms_instance->PopEnable(); }

// 1800E9930  code/engineservices/timer/budgettimer.cpp:737
CBudgetTimer::Scope::Scope() { ms_instance->Start(); }

// 1800E9980  code/engineservices/timer/budgettimer.cpp:744
CBudgetTimer::Scope::~Scope() { ms_instance->Pause(); }
