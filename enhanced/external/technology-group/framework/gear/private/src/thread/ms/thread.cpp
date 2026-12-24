// P0060. No thread is tied to a processor (B0081, B0083). What the game passes is either the first 32 bits of the process's
// own mask, which changes nothing, or one processor, which becomes a preference.
#include "external/gear/thread/thread.h"
#include "fc4_win32.h"

FC4_WINAPI uint32 SetThreadIdealProcessor(void* thread, uint32 processor);

namespace Gear {
bool Thread::InternalSetAffinity() {
    if (m_Affinity == -1)
        return false;
    const uint32 mask = (uint32)m_Affinity;
    if (m_handle && mask && !(mask & (mask - 1)))
        SetThreadIdealProcessor(m_handle, (uint32)__builtin_ctz(mask));
    return true;
}
}  // namespace Gear
