#include "code/crygame/component/taggablecomponent.h"
#include "fov/fov.h"
#include "runtime/enhanced.h"

FC4_CRT float tanf(float x);
FC4_ORIGINAL(void, OriginalUpdateTagIndicator, "?UpdateTagIndicator@CTaggableComponent@@AEAAXM@Z",
             CTaggableComponent* self, float deltaTime);

// P0082. 180E907D0
// The sign above something tagged grows with distance and the game's field of view, to look the same size everywhere. It
// has to grow with the field of view that is shown.
void CTaggableComponent::UpdateTagIndicator(float deltaTime) {
    const float scaleX = m_tagIndicatorScaleX, scaleY = m_tagIndicatorScaleY;
    const SPlayerView& view = g_playerView;
    if (view.m_inUse && view.m_shownFov != view.m_fov) {
        const float wider = tanf(view.m_shownFov * 0.5f) / tanf(view.m_fov * 0.5f);
        m_tagIndicatorScaleX *= wider;
        m_tagIndicatorScaleY *= wider;
    }
    OriginalUpdateTagIndicator(this, deltaTime);
    m_tagIndicatorScaleX = scaleX;
    m_tagIndicatorScaleY = scaleY;
}
