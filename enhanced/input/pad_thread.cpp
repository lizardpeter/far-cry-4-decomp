#include "input/pad_thread.h"
#include "framepacing/framepacer.h"
#include "windows_decls.h"

FC4_WINAPI void* CreateWaitableTimerExW(void* attributes, const wchar_t* name, unsigned long flags, unsigned long access);
FC4_WINAPI int SetWaitableTimer(void* timer, const long long* due, long period, void* routine, void* argument, int resume);
FC4_WINAPI unsigned long WaitForSingleObject(void* handle, unsigned long milliseconds);
FC4_WINAPI void* CreateThread(void* attributes, unsigned long long stack, unsigned long (*start)(void*), void* argument,
                              unsigned long flags, unsigned long* id);
FC4_WINAPI int CloseHandle(void* handle);

namespace PadThread {
static int s_used = NO_PAD;
static Sample s_samples[SAMPLE_CAPACITY];
static long long s_count;

long long GetSampleCount() { return __atomic_load_n(&s_count, __ATOMIC_ACQUIRE); }

bool GetSample(long long number, Sample& out) {
    if (number < 0 || number >= GetSampleCount())
        return false;
    out = s_samples[number % SAMPLE_CAPACITY];
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return number > GetSampleCount() - SAMPLE_CAPACITY;  // the thread may be writing the one after the newest
}

void Look(int pad) {
    static int s_last = NO_PAD;
    static uint32 s_packet;
    _XINPUT_STATE state = {};
    if (XInputGetState((uint32)pad, &state) != 0) {
        s_last = NO_PAD;
        return;
    }
    if (pad == s_last && state.dwPacketNumber == s_packet)
        return;
    s_last = pad;
    s_packet = state.dwPacketNumber;
    s_samples[s_count % SAMPLE_CAPACITY] = {PerformanceTicks(), state.Gamepad};
    __atomic_store_n(&s_count, s_count + 1, __ATOMIC_RELEASE);
}

static unsigned long Run(void*) {
    void* timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, 0x1F0003);
    if (!timer)
        timer = CreateWaitableTimerExW(nullptr, nullptr, 0, 0x1F0003);
    while (timer) {
        const int pad = __atomic_load_n(&s_used, __ATOMIC_ACQUIRE);
        if (pad != NO_PAD)
            Look(pad);
        const long long due = pad != NO_PAD ? -10000 : -1000000;  // 1 ms, or 100 without a pad
        if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, 0))
            break;
        WaitForSingleObject(timer, 1000);
    }
    return 0;
}

void Use(int pad) {
    static bool s_isStarted;
    __atomic_store_n(&s_used, pad, __ATOMIC_RELEASE);
    if (pad == NO_PAD || s_isStarted)
        return;
    s_isStarted = true;
    if (void* thread = CreateThread(nullptr, 0, Run, nullptr, 0, nullptr))
        CloseHandle(thread);
}
}  // namespace PadThread
