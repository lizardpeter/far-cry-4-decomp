#pragma once
#include "input/raw_input.h"

namespace RawInput {
// Keep the 256 acquire loads next to the counters instead of calling GetChanges
// once per key. A vector load would race the producer's individual stores.
inline void AdvanceKeys(Switch* history, const unsigned* changes, unsigned char* keys) {
    for (int key = 0; key < 256; ++key)
        keys[key] = history[key].Next(__atomic_load_n(changes + key, __ATOMIC_ACQUIRE)) ? 0x80 : 0;
}
} // namespace RawInput
