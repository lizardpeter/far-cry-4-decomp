#include "code/graphicsdatabase/base/sceneobjectmanager.h"
#include "latch/late_latch.h"
#include "runtime/enhanced.h"
#include "tick/tick.h"

FC4_ORIGINAL(void, OriginalSynchronize, "?Synchronize@CSceneObjectManager@@QEAAXXZ", CSceneObjectManager* self);

// P0051 (B0115). 1801C2B00
// What the late latch needs goes to the render thread together with the scene cameras.
void CSceneObjectManager::Synchronize() {
    OriginalSynchronize(this);
    LateLatchHandOver();
    Ticks::HandOver();
}
