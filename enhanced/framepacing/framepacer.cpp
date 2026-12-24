#include "code/engineservices/timer/budgettimer.h"
#include "present/present.h"
#include "present/reflex.h"
#include "framepacing/framepacer.h"
#include "runtime/settings.h"
#include "windows_decls.h"

FC4_WINAPI void* CreateWaitableTimerExW(void* attributes, const wchar_t* name, unsigned long flags, unsigned long access);
FC4_WINAPI int SetWaitableTimer(void* timer, const long long* due, long period, void* routine, void* argument, int resume);
FC4_WINAPI unsigned long WaitForSingleObject(void* handle, unsigned long milliseconds);
FC4_EXTERN_STATIC(bool, g_hasFocus);  // from WM_ACTIVATE

long long PerformanceTicks() {
    _LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return ticks.QuadPart;
}

long long PerformanceFrequency() {
    static long long frequency;
    if (!frequency)
        QueryPerformanceFrequency((_LARGE_INTEGER*)&frequency);
    return frequency;
}

// How much earlier than wanted the timer is asked to wake us, in seconds; the rest is spent spinning. It follows the
// timer's own lateness: about half a millisecond for a high-resolution timer, a whole system tick for an ordinary one.
static const double kLongestEarly = 0.017, kShortestEarly = 0.0002;
static double s_early = 0.001;

static void WaitUntil(long long target) {
    static void* timer;
    if (!timer) {
        timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, Windows 10 1803 */,
                                       0x1F0003);
        if (!timer) {
            timer = CreateWaitableTimerExW(nullptr, nullptr, 0, 0x1F0003);
            s_early = kLongestEarly;
        }
    }
    const double period = 1.0 / PerformanceFrequency();
    const double sleep = (target - PerformanceTicks()) * period - s_early;
    if (timer && sleep > 0.0) {
        const long long due = -(long long)(sleep * 1e7);
        if (due < 0 && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, 0)) {
            const long long wanted = target - (long long)(s_early / period);
            WaitForSingleObject(timer, (unsigned long)(sleep * 1000.0) + 100);
            const double late = (PerformanceTicks() - wanted) * period * 1.25;
            s_early = late > s_early ? late : s_early + (late - s_early) * (1.0 / 64.0);
            s_early = s_early < kShortestEarly ? kShortestEarly : s_early > kLongestEarly ? kLongestEarly : s_early;
        }
    }
    while (PerformanceTicks() < target)
        __builtin_ia32_pause();
}

// The start of the next frame in the cadence, in ticks. The ticks that `limit` doesn't divide are carried on, so that n
// frames take exactly n / limit seconds. A frame that comes much too late starts a new cadence: the ones after it
// aren't squeezed.
static long long NextFrame(long long now, int limit) {
    static long long due;
    static int last, carried;
    const long long frequency = PerformanceFrequency();
    long long interval = frequency / limit;
    if (limit != last)
        carried = 0;
    carried += (int)(frequency % limit);
    if (carried >= limit) {
        carried -= limit;
        ++interval;
    }
    due += interval;
    if (limit != last || now - due > interval / 4 || due - now > interval) {
        due = now;
        carried = 0;
    }
    last = limit;
    return due;
}

// Starting early only makes the input older while the engine thread is faster than the render thread or the GPU: it is
// done and waits. So it starts later by the shortest idle time of the last frames, less a margin that keeps the render
// thread from ever waiting for it.
static const int kIdleFrames = 16;
static double s_startDelay;

void ReportEngineIdle(double waited, double frameTime) {
    static double idle[kIdleFrames];
    static int next;
    idle[next] = s_startDelay + waited;
    next = (next + 1) % kIdleFrames;
    double shortest = idle[0];
    for (double time : idle)
        shortest = time < shortest ? time : shortest;
    const double delay = shortest - (0.0005 + 0.05 * frameTime);
    s_startDelay = delay < 0.0 ? 0.0 : delay > 0.05 ? 0.05 : delay;
}

// CWorld::Update, just before CTimer::Update, starts the clock of the frame's budget for loading (1.5 to 15 ms), and
// CRequestManager::Update, just after it, streams nothing if that has run out. A wait here isn't work: counted in, it
// uses the budget up in every frame, and what is being loaded never arrives.
struct NotFromLoadingBudget {
    const long long m_start = PerformanceTicks();
    ~NotFromLoadingBudget() {
        if (CBudgetTimer* budget = CBudgetTimer::GetInstance())
            budget->LeaveOut(PerformanceTicks() - m_start);
    }
};

void WaitForFrameStart() {
    NotFromLoadingBudget wait;
    EnhancedWaitForPresent();
    EnhancedReflexBeginFrame();

    int limit = g_settings.max_fps;
    if (!g_hasFocus && g_settings.max_fps_unfocused && (!limit || g_settings.max_fps_unfocused < limit))
        limit = g_settings.max_fps_unfocused;

    const long long now = PerformanceTicks();
    long long start = now + (long long)(s_startDelay * PerformanceFrequency());
    if (limit) {
        const long long due = NextFrame(now, limit);
        start = due > start ? due : start;
    }
    if (start > now)
        WaitUntil(start);
}
