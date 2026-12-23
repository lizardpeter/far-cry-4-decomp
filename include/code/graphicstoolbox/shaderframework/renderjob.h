// CRenderJob: one draw (partial).
#pragma once
#include "fc4.h"

class IGeometryProvider;
class IShaderParameterProvider;

class CRenderJob {
public:
    uint64 m_shaderID;  // docs/shaders.md
    unsigned int m_renderStatesId;
    IGeometryProvider* m_geometryProvider;
    unsigned char unk_18[0x14];
    int m_layerId;
    float m_sortingZ;
    const IShaderParameterProvider* m_parameterProviders[1];  // 16 on Xbox 360; the count isn't known here
};
FC4_OFFSET(CRenderJob, m_layerId, 0x2c);
FC4_OFFSET(CRenderJob, m_parameterProviders, 0x38);
