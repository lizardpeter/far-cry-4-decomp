// code/graphicsdatabase/scenegraph/scenerendererconfig.h (partial): what the game tells the renderer once a frame. Member
// names are Xbox 360's; PC has four bytes more before all of them.
#pragma once
#include "code/core/math/vector.h"

class CSceneRendererConfig {
public:
    static const CSceneRendererConfig* ReadCopy();  // the renderer's

    char unk_00[0xC];
    float m_synchedGameTime;
    char unk_10[0x34 - 0x10];
    // A distance, and what everything beyond it is divided by.
    ndVec_tpl<float, 2> m_rangeDepthCompression;
};
FC4_OFFSET(CSceneRendererConfig, m_rangeDepthCompression, 0x34);
