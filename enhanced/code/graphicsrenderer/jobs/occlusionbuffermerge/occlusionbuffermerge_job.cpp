// P0153. 1819F7A70. Use the game's accessors for the packed job stream table.
#include "simd/occlusion.h"

class StreamSplitter;
extern "C" {
__declspec(dllimport) unsigned long long Parameter(StreamSplitter*, int) __asm__("?GetRawParameter@StreamSplitter@@AEAA_KH@Z");
__declspec(dllimport) const unsigned* Input(StreamSplitter*, int) __asm__("?GetRawInput@StreamSplitter@@AEAAPEBXH@Z");
__declspec(dllimport) unsigned* Output(StreamSplitter*, int) __asm__("?GetRawOutput@StreamSplitter@@AEAAPEAXH@Z");
}

void OcclusionBufferMerge(StreamSplitter& streams) {
    const unsigned count = (unsigned)Parameter(&streams, 0);
    unsigned* depth = Output(&streams, 0);
    unsigned* low = Output(&streams, 1);
    unsigned* high = Output(&streams, 2);
    if (count < 2)
        return Occlusion::Run(depth, nullptr, depth, low, high);
    const unsigned* first = Input(&streams, 0);
    for (unsigned i = 1; i < count; ++i) {
        const unsigned* next = Input(&streams, i);
        const bool last = i + 1 == count;
        Occlusion::Run(first, next, depth, last ? low : nullptr, last ? high : nullptr);
        first = depth;
    }
}
