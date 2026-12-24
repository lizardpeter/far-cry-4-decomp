// CRenderStates: the fixed-function state of a draw, packed. Numbers are Direct3D 11's (D3D11_BLEND, D3D11_COMPARISON_FUNC,
// D3D11_STENCIL_OP...). Names from the Xbox 360 build where it has the member; the rest are ours.
#pragma once
#include "fc4.h"

class CRenderStates {
public:
    enum ValidState {  // which states were set: our names, from the setters
        AlphaBlendEnable = 0x1,
        SrcBlend = 0x2,
        DestBlend = 0x4,
        BlendOp = 0x8,
        ZWriteEnable = 0x10,
        ZEnable = 0x20,
        ZFunc = 0x40,
        ColorWriteEnable = 0x80,
        AlphaTestEnable = 0x100,
        CullMode = 0x800,
    };

    uint64 m_validStates : 32;
    uint64 unk_flags : 13;
    uint64 m_alphaBlendEnable : 1;
    uint64 m_zWriteEnable : 1;
    uint64 m_zEnable : 1;
    uint64 m_alphaTestEnable : 1;
    uint64 m_stencilEnable : 1;
    uint64 m_cullBack : 1;   // D3D11_CULL_BACK, whatever the next says
    uint64 m_cullFront : 1;  // D3D11_CULL_FRONT
    uint64 m_multisampleEnable : 1;
    uint64 m_separateAlphaBlendEnable : 1;
    uint64 m_scissorEnable : 1;
    uint64 m_wireframeEnable : 1;
    uint64 m_alphaToCoverageEnable : 1;
    uint64 unk_39 : 3;
    uint64 m_alphaBlendEnable1 : 1;
    uint64 m_alphaBlendEnable2 : 1;
    uint64 m_alphaBlendEnable3 : 1;  // and target 4's
    uint64 unk_3f : 1;

    uint64 m_alphaRef : 8;
    uint64 m_alphaFunc : 4;
    uint64 m_stencilFail : 4;
    uint64 m_stencilZFail : 4;
    uint64 m_stencilPass : 4;
    uint64 m_stencilFunc : 4;
    uint64 m_category : 6;
    uint64 m_zFunc : 4;
    uint64 unk_66 : 2;
    uint64 m_stencilRef : 8;
    uint64 m_srcBlendAlpha : 5;
    uint64 m_destBlendAlpha : 5;
    uint64 m_blendOpAlpha : 3;
    uint64 m_blendOp : 3;

    uint64 m_stencilMask : 8;
    uint64 m_stencilWriteMask : 8;
    uint64 m_colorWriteEnable0 : 4;
    uint64 m_colorWriteEnable1 : 4;
    uint64 m_colorWriteEnable2 : 4;
    uint64 m_colorWriteEnable3 : 4;
    uint64 m_colorWriteEnable4 : 4;
    uint64 unk_a4 : 28;

    // Of each render target. Target 0's operation is m_blendOp.
    uint64 m_srcBlend0 : 5;
    uint64 m_destBlend0 : 5;
    uint64 m_srcBlend1 : 5;
    uint64 m_destBlend1 : 5;
    uint64 m_blendOp1 : 3;
    uint64 m_srcBlend2 : 5;
    uint64 m_destBlend2 : 5;
    uint64 m_blendOp2 : 3;
    uint64 m_srcBlend3 : 5;
    uint64 m_destBlend3 : 5;
    uint64 m_blendOp3 : 3;
    uint64 m_srcBlend4 : 5;
    uint64 m_destBlend4 : 5;
    uint64 m_blendOp4 : 3;
    uint64 unk_fe : 2;

    float m_depthBias;  // in depths, not in steps of the depth buffer
    float m_slopeScaleDepthBias;
};
FC4_OFFSET(CRenderStates, m_depthBias, 0x20);
