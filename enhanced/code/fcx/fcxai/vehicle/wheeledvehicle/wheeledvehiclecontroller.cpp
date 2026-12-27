#include "framepacing/smoothing.h"
#include "runtime/enhanced.h"

class CWheeledVehicleController {  // partial
protected:
    virtual void UpdateEffectiveInputs(float deltaTime);

    char unk_08[0x1990 - 8];
    float m_steeringAnimation;  // our name
};

FC4_ORIGINAL(void, OriginalUpdateEffectiveInputs, "?UpdateEffectiveInputs@CWheeledVehicleController@@MEAAXM@Z",
             CWheeledVehicleController* self, float deltaTime);

// P0165 (B0164). 1817BFA20  The hands of an AI driver; the steering itself is linear in time.
void CWheeledVehicleController::UpdateEffectiveInputs(float deltaTime) {
    const float before = m_steeringAnimation;
    OriginalUpdateEffectiveInputs(this, deltaTime);
    if (m_steeringAnimation != before && m_steeringAnimation != 0.0f && deltaTime > 0.0f)
        m_steeringAnimation = SmoothForFrame(before, m_steeringAnimation, 0.1, deltaTime);
}
