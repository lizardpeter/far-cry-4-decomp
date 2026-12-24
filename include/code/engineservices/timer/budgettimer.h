// CBudgetTimer: how long loading and other sliced work may take from a frame. Work that runs out of time is left on a
// fiber and goes on next frame.
#pragma once
#include "code/core/basic/timer.h"
#include "code/core/basic/callback.h"
#include "code/core/containers/vector.h"
#include "external/gear/shears/ltsync.h"

// Two pointers: the object, whose top bit marks an invoker the callback owns, and the function called with it.
template <> class CSimpleCallback<bool()> {
public:
    __forceinline bool Call() const { return m_function(m_object); }

private:
    void* m_object;
    bool (*m_function)(void*);
};

class EntityId;
template <class T> struct LessThan;
template <class First, class Second> struct Pair;
template <class Key, class T, class Less, class Lock, class Container> class ndVectorMap;

class CEntityIdPatcher {
public:
    typedef ndVectorMap<EntityId, EntityId, LessThan<EntityId>, NoLock, ndVector<Pair<EntityId, EntityId>>> IdsTable;

    static void AddIdsTable(const IdsTable& ids);
    static void RemoveIds(const IdsTable& ids);
    static __forceinline const IdsTable* GetIdsTable() { return ms_idsTable; }  // our name

private:
    FC4_EXTERN_MEMBER const IdsTable* ms_idsTable;
};

struct CSysTimer {
    __forceinline void Reset(float lifeTime) {
        m_startTime = CHighPerfTimer::GetTimeValue();
        m_lifeTime = lifeTime;
    }
    __forceinline float Stop() const { return CHighPerfTimer::GetDeltaInSeconds(m_startTime, CHighPerfTimer::GetTimeValue()); }
    __forceinline bool HasExpired() const { return Stop() >= m_lifeTime; }

    uint64 m_startTime;
    float m_lifeTime;
};
FC4_SIZE(CSysTimer, 0x10);

class CBudgetTimerBase {
protected:
    virtual ~CBudgetTimerBase() {}

private:
    virtual void PrivateDoExec() = 0;
};

class CBudgetTimer : private CBudgetTimerBase {
public:
    // Charges the time between its constructor and destructor to the budget.
    class Scope {
    public:
        Scope();
        ~Scope();
    };
    class ScopeDisabler {
    public:
        ScopeDisabler();
        ~ScopeDisabler();
    };

    void Initialize(bool enabled);
    void Reset();  // once a frame: the period again
    bool IsElapsed() const;
    float GetCurrentLoadCost();  // 0 to 1
    bool IsFiberExecuteInProgress() const;
    bool IsOnFiber() const;
    void ForceFiberCompletion(bool purgeQueue);
    bool ExecOnFiber(const CSimpleCallback0<void>& func, bool enqueueIfOccupied, const CSimpleCallback0<void>& postfunc);
    bool ExecTimeSlicedOnFiber(const CSimpleCallback0<void>& func, bool enqueueIfOccupied,
                               const CSimpleCallback0<void>& postfunc);
    void Update();
    void CheckTimerFromFiber() const;  // for the work on the fiber: gives way when the time is up

    static __forceinline CBudgetTimer* GetInstance() { return ms_instance; }
    __forceinline bool IsEnabled() const { return m_enabledStack[m_enabledStack.Size() - 1]; }
    __forceinline void PushEnable(bool enabled) {
        m_enabledStack.PushBack(enabled);
        if (!enabled)
            ForceFiberCompletion(true);
    }
    __forceinline void PopEnable() { m_enabledStack.PopBack(); }

protected:
    FC4_EXTERN_MEMBER CBudgetTimer* ms_instance;
    virtual ~CBudgetTimer();

private:
    enum ForceMode { ForceMode_None, ForceMode_One, ForceMode_All };

    // ndVector<bool> as far as it is used here
    struct EnabledStack : ndVector<bool> {
        __forceinline void PushBack(bool enabled) { *MoreItems(End(), 1) = enabled; }
        __forceinline void PopBack() { --m_properties.m_size; }
    };

    __forceinline void Start() {
        if (IsEnabled())
            m_timer->Reset(m_remainingTime);
    }
    void Pause();
    void ComputePeriod();
    void ResumeFiber();
    bool FiberExecute(const CSimpleCallback0<void>& func, const CSimpleCallback0<void>& postfunc);
    bool FiberReturnToEngine();
    virtual void PrivateDoExec();
    __forceinline bool GetBoostPeriod() const {
        for (const CSimpleCallback<bool()>*it = m_boostPeriodFuncs.Begin(), *end = m_boostPeriodFuncs.End(); it != end; ++it)
            if (it->Call())
                return true;
        return false;
    }

    friend struct CBudgetTimerLayout;
    CSysTimer* m_timer;
    long long m_timeSinceLastUpdate;  // the counter at the last ComputePeriod
    float m_maxPeriodSetup;           // seconds, as the others
    float m_maxPeriod;
    float m_maxPeriodCommand;
    float m_coolDown;
    float m_coolDownSetup;
    float m_period;
    float m_periodCommand;
    float m_usedTime;
    float m_remainingTime;
    float m_loadCost;
    float m_speed;
    EnabledStack m_enabledStack;
    struct Task : Gear::Shears::LonerTask {
    } m_task;  // CBudgetTimerFiberTask: calls PrivateDoExec
    CSimpleCallback0<void> m_func;
    CSimpleCallback0<void> m_postFunc;
    mutable bool m_onFiber;
    ForceMode m_forceCompletion;
    // While work on the fiber is interrupted, the ids it was loading with, and whether there are any
    mutable const CEntityIdPatcher::IdsTable* m_backupIdPathMap;
    mutable bool m_restorIdPatchMap;
    ndVector<CSimpleCallback<bool()>> m_boostPeriodFuncs;
    ndVector<void*> m_queued;  // of SacPair<CSimpleCallback0<void>, CSimpleCallback0<void>>
};
FC4_SIZE(CBudgetTimer, 0xF0);
struct CBudgetTimerLayout {
    FC4_OFFSET(CBudgetTimer, m_speed, 0x40);
    FC4_OFFSET(CBudgetTimer, m_enabledStack, 0x48);
    FC4_OFFSET(CBudgetTimer, m_task, 0x58);
    FC4_OFFSET(CBudgetTimer, m_func, 0x98);
    FC4_OFFSET(CBudgetTimer, m_onFiber, 0xB8);
    FC4_OFFSET(CBudgetTimer, m_boostPeriodFuncs, 0xD0);
};
