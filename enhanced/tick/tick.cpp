#include "tick/tick.h"
#include "code/engineservices/timer/timer.h"
#include "framepacing/framepacer.h"
#include "latch/late_latch.h"
#include "runtime/settings.h"
#include "tick/blend.h"

namespace Ticks {
static bool s_areOn, s_isRunning;
static float s_blend;
static int s_ticksShown;                              // since the last frame that was drawn
static float s_lastBlend, s_length, s_drawnLength;    // the last: the render thread's
static int s_seen[2];                                 // the clock's count at the last frame and the one before
static bool s_isDrawn;                                // s_drawnLength is one

double GetLength() { return g_settings.tick_rate > 0 ? 1.0 / g_settings.tick_rate : 0.0; }
float GetBlend() { return s_blend; }
bool IsRunning() { return s_isRunning; }
bool AreOn() { return s_areOn; }

bool BeginFrame(int& due) {
    CTimer* timer = CTimer::GetInstance();
    const bool wereOn = s_areOn;
    // A paused game has menus and nothing that moves. Its updates follow the frames, so that a menu answers in the next.
    s_areOn = g_settings.tick_rate > 0 && timer && !timer->IsGamePaused() && !timer->IsGamePausedByCheat();
    due = 1;
    if (!s_areOn) {
        if (wereOn) {
            Blend::Forget();
            LateLatchForget();
        }
        s_lastBlend = 1.0f;
        return false;
    }
    WaitForFrameStart();
    due = timer->TakeDueTicks(GetLength(), s_blend);
    s_ticksShown = due;
    if (!wereOn)
        s_seen[0] = s_seen[1] = static_cast<int>(timer->GetFrameCounter()) - 1;
    return true;
}

void Begin() {
    Blend::Restore();
    s_isRunning = true;
}

void End() {
    s_isRunning = false;
    LateLatchEndTick();
    Blend::EndTick();
}

void Show() {
    const CTimer* timer = CTimer::GetInstance();
    s_length = (s_ticksShown + s_blend - s_lastBlend) * timer->GetFrameSysTime();
    if (s_length < 0.0f)
        s_length = 0.0f;
    s_lastBlend = s_blend;
    s_seen[1] = s_seen[0];
    s_seen[0] = static_cast<int>(timer->GetFrameCounter());
    Blend::Show(s_blend);
}

void HandOver() {
    s_isDrawn = s_areOn;
    s_drawnLength = s_length;
}

bool GetDrawnLength(float& seconds) {
    seconds = s_drawnLength;
    return s_isDrawn;
}

bool GetSeenSince(int& update) {
    update = s_seen[1];
    return s_areOn;
}
}  // namespace Ticks
