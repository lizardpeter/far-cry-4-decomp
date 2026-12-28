#include "code/engineservices/timer/timer.h"
#include "runtime/enhanced.h"
#include "tick/tick.h"

namespace Gear { template <class T> class Vector3 { public: T x, y, z; }; }

class CDuniaSimulationRenderData {
public:
    virtual void GetVisibilityInfo(bool& isVisible, float& distance, Gear::Vector3<float>& cameraPosition);

private:
    unsigned char m_unknown[0x128];
    uint32 m_renderDataHandle;  // +0x130
};

struct TreeVisibility {
    int update;  // when it was last drawn, by the clock's count of updates
    float distanceSquared;
    Gear::Vector3<float> cameraPosition;
};

// ms_typeInfo of CRealtreeRenderData: at +0x40 the list of the renderer's objects
FC4_EXTERN unsigned char g_treeTypeInfo[] __asm__("?ms_typeInfo@CRealtreeRenderData@@2V?$CSceneObjectTypeInfo@VCRealtreeRenderData@@@@A");

// P0170. 18028F280
// The simulation of a tree asks whether it is in view. The original takes the last two updates for the last two frames. With several
// ticks a frame, a tree in view would count as unseen in most of them.
void CDuniaSimulationRenderData::GetVisibilityInfo(bool& isVisible, float& distance, Gear::Vector3<float>& cameraPosition) {
    const unsigned char* const* list = **reinterpret_cast<const unsigned char* const* const* const*>(g_treeTypeInfo + 0x40);
    const TreeVisibility& last = **reinterpret_cast<const TreeVisibility* const*>(list[m_renderDataHandle & 0xFFFFFF] + 0x18);
    int since;
    if (!Ticks::GetSeenSince(since))
        since = static_cast<int>(CTimer::GetInstance()->GetFrameCounter()) - 2;
    if (last.update)
        isVisible = last.update >= since;
    distance = __builtin_sqrtf(last.distanceSquared);
    cameraPosition = last.cameraPosition;
}
