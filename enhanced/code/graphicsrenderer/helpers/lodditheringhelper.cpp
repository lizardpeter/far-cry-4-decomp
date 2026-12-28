// A model that changes its level of detail dissolves from one into the other in 0.8 s, in less when many do.
#include "runtime/enhanced.h"
#include "tick/tick.h"

namespace LodTransition {
// 182C1A098, as far as BeginFrame needs it
struct Counts {
    unsigned char activeAnimations[0x4018];
    int near, far;  // models that were dissolving in the last frame
};
struct CExecutionContext {
    Counts* counts;
    float step;                 // the share of a transition that a frame is worth
    uint32 step16, laterStep16;  // for models that count in sixteenths: before and after the shadows
};
FC4_EXTERN CExecutionContext g_executionContext __asm__("?g_executionContext@LodTransition@@3UCExecutionContext@1@A");
FC4_EXTERN float s_remainder __asm__("?s_remainder@?1??InitFrameStep@SSimpleInstance@LodTransition@@SAKM@Z@4MA");

FC4_ORIGINAL(void, OriginalBeginFrame, "?BeginFrame@LodTransition@@YAXXZ");

// P0169. 180237AC0
// This is called once for every frame that is drawn, but the original steps by the length of the clock's last update. With ticks
// that is a tick, whatever the frame's length.
void BeginFrame() {
    float length;
    if (!Ticks::GetDrawnLength(length))
        return OriginalBeginFrame();
    const Counts& counts = *g_executionContext.counts;
    const float near = counts.near * 0.002f, far = counts.far * (1.0f / 300.0f), before = s_remainder;
    OriginalBeginFrame();
    float load = ((near > far ? near : far) - 0.75f) * 4.0f;
    load = load < 0.0f ? 0.0f : load > 1.0f ? 1.0f : load;
    const float step = length / (0.8f - load * 0.4f);
    g_executionContext.step = step;
    float sum = before + step;
    g_executionContext.step16 = static_cast<uint32>(sum * 16.0f);
    sum += step * 0.1f - g_executionContext.step16 * 0.0625f;
    g_executionContext.laterStep16 = static_cast<uint32>(sum * 16.0f);
    s_remainder = sum - g_executionContext.laterStep16 * 0.0625f;
}
}  // namespace LodTransition
