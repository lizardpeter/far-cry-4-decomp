#include "code/sound/emittermanager.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdateObstruction, "?UpdateObstruction@CSoundEmitterManager@@QEAAXM@Z",
             CSoundEmitterManager* self, float deltaTime);

// P0034. 1804B9450
// Each call traces rays for five emitters and moves what is heard of them halfway to the result. The original calls it
// once a frame, so sounds behind walls are muffled sooner the higher the frame rate, and more rays are traced. Here it is
// 60 times a second.
void CSoundEmitterManager::UpdateObstruction(float deltaTime) {
    static float gathered;
    const float period = 1.0f / 60.0f;
    gathered += deltaTime;
    if (gathered > 0.1f)
        gathered = 0.1f;
    for (; gathered >= period; gathered -= period)
        OriginalUpdateObstruction(this, period);
}
