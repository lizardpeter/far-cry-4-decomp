// code/crygame/component/taggablecomponent.h (partial): something that binoculars can tag, with the sign above it.
#pragma once
#include "code/engine/entity/entity.h"

class CTaggableComponent : public CEntityComponent {
public:
    char unk_18[0x3C];
    float m_tagIndicatorScaleX;
    float m_tagIndicatorScaleY;

private:
    void UpdateTagIndicator(float deltaTime);
};
FC4_OFFSET(CTaggableComponent, m_tagIndicatorScaleX, 0x54);
