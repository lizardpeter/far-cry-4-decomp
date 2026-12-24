// code/graphicsrenderer/renderer/scenerendererframegraph.cpp (partial): the fog's constants
#include "code/graphicsrenderer/renderer/viewportshaderparameterprovider.h"

FC4_CRT float expf(float x);

class CSceneEnvironment {
public:
    static const CSceneEnvironment* ReadCopy();

    char unk_00[0x2C];  // our names
    float m_fogStart;
    float m_fogEnd;
    float m_heightFogFollowsCamera;
    float unk_38;
    float m_fogDensity;
    float m_heightFogBase;
    float m_heightFogFalloff;
    float m_fogParam3;
};
FC4_OFFSET(CSceneEnvironment, m_fogDensity, 0x3C);

class CSceneRendererFrameGraph {
public:
    static void SetupViewportFog(CViewportShaderParameterProvider* provider, const CControlCamera& camera,
                                 const ndVec_tpl<float, 4>& fogSHR, const ndVec_tpl<float, 4>& fogSHG,
                                 const ndVec_tpl<float, 4>& fogSHB, float unused, bool enabled);
};

// 1802FEE70  Of the camera, only its height and clip distances matter: turning it changes nothing here.
void CSceneRendererFrameGraph::SetupViewportFog(CViewportShaderParameterProvider* provider, const CControlCamera& camera,
                                                const ndVec_tpl<float, 4>& fogSHR, const ndVec_tpl<float, 4>& fogSHG,
                                                const ndVec_tpl<float, 4>& fogSHB, float, bool enabled) {
    const float kExpToExp2 = 1.44269504f;  // 1 / ln 2
    float start = camera.GetZMin(), end = camera.GetZMax();
    float followsCamera = 0.0f, density = 0.0f, base = 0.0f, falloff = 0.0f, param3 = 0.0f;
    if (const CSceneEnvironment* environment = CSceneEnvironment::ReadCopy()) {
        start = environment->m_fogStart;
        end = environment->m_fogEnd;
        followsCamera = environment->m_heightFogFollowsCamera;
        density = enabled ? environment->m_fogDensity * kExpToExp2 : 0.0f;
        base = environment->m_heightFogBase;
        falloff = environment->m_heightFogFalloff;
        param3 = environment->m_fogParam3;
    }
    const float height = camera.GetPosition().z;
    const float range = end - start;
    provider->m_fogSHR = fogSHR;
    provider->m_fogSHG = fogSHG;
    provider->m_fogSHB = fogSHB;
    provider->m_fogParams = ndVec4f(-1.0f / range * start, 1.0f / range, range * density, range * param3);
    const float amount = expf(-((height * -followsCamera + height - base) * falloff));
    provider->m_heightFogParams = ndVec4f(amount, falloff * kExpToExp2, 0, 0);
}
