// code/graphicsrenderer/renderer/viewportshaderparameterprovider.h (partial): what every shader can read about the view.
// Member names are Xbox 360's; an offset without a match there is unk_.
#pragma once
#include "code/graphicstoolbox/controlcamera.h"
#include "code/graphicstoolbox/shaderhandler/shaderparameter.h"

class CShaderParameterIndirectTexture;
using ndVec4f = ndVec_tpl<float, 4>;

template <typename PROVIDER, typename TEXTURE>
class CViewportShaderParameterProviderBase : public IShaderParameterProvider {
public:
    CViewportShaderParameterProviderBase& operator=(const CViewportShaderParameterProviderBase& provider);

    // jitterOffsets: in clip space, for temporal anti-aliasing. The two matrices are renderCamera's, without it.
    void SetCameraParameters(const CControlCamera& renderCamera, const CControlCamera& cullingCamera,
                             const ndVec_tpl<float, 3>& viewPoint,
                             const ndVec_tpl<float, 3>& renderCameraPositionFractions,
                             const Matrix44_tpl<float>& viewProjectionMatrix, const Matrix44_tpl<float>& projectionMatrix,
                             const ndVec_tpl<float, 2>& jitterOffsets);
    void SetPreviousCamera(const CControlCamera& camera);

    // zMin, zMax, their difference and its inverse
    struct CCameraDistances {
        float m_zMin, m_zMax, m_range, m_invRange;
    };

    CShaderParameter<Matrix44_tpl<float>> m_viewProjectionMatrix;
    CShaderParameter<Matrix44_tpl<float>> m_projectionMatrix;
    CShaderParameter<Matrix44_tpl<float>> m_invProjectionMatrix;
    CShaderParameter<Matrix44_tpl<float>> m_viewMatrix;
    CShaderParameter<Matrix44_tpl<float>> m_invViewMatrix;
    CShaderParameter<Matrix44_tpl<float>> m_viewRotProjectionMatrix;  // for positions relative to the camera
    CShaderParameter<Matrix44_tpl<float>> m_viewRotProjectionMatrix_Previous;
    CShaderParameter<ndVec4f> m_viewPoint_ShadowProjDepthMin;
    CShaderParameter<ndVec4f> m_cameraPosition_DistanceScale;
    CShaderParameter<ndVec4f> m_cameraPosition_DistanceScale_Previous;
    CShaderParameter<ndVec4f> m_cameraPositionFractions_ZOffsetWS;
    CShaderParameter<ndVec_tpl<float, 3>> m_cameraRight;
    CShaderParameter<ndVec4f> m_cameraDirection_FOVDeg;
    CShaderParameter<ndVec_tpl<float, 3>> m_cameraUp;
    CShaderParameter<ndVec4f> m_cameraDistances;  // CCameraDistances
    CShaderParameter<ndVec4f> m_depthScale;
    CShaderParameter<ndVec4f> m_cameraNearPlaneSize;  // width, height, diagonal, distance of a corner from the eye
    CShaderParameter<ndVec4f> m_fogSHR;
    CShaderParameter<ndVec4f> m_fogSHG;
    CShaderParameter<ndVec4f> m_fogSHB;
    CShaderParameter<ndVec4f> m_fogParams;
    CShaderParameter<ndVec4f> m_heightFogParams;
    CShaderParameter<ndVec4f> m_ambientOcclusionRanges_SunOcclusionFactor;
    CShaderParameter<ndVec4f> m_viewportSize;
    CShaderParameter<ndVec4f> m_depthTextureScaleOffset;
    char unk_490[0x650 - 0x490];
    CShaderParameter<ndVec4f> m_bloomAdaptationFactor;
    CShaderParameter<Matrix44_tpl<float>> m_cullingViewProjectionMatrix;
    CShaderParameter<ndVec4f> m_sunDirection;
    CShaderParameter<ndVec_tpl<float, 2>> m_motionVectorOffsets;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CViewportShaderParameterProviderBase, m_viewPoint_ShadowProjDepthMin, 0x250);
        FC4_OFFSET(CViewportShaderParameterProviderBase, m_cameraDistances, 0x330);
        FC4_OFFSET(CViewportShaderParameterProviderBase, m_viewportSize, 0x450);
        FC4_OFFSET(CViewportShaderParameterProviderBase, m_cullingViewProjectionMatrix, 0x670);
        FC4_OFFSET(CViewportShaderParameterProviderBase, m_motionVectorOffsets, 0x6E0);
    }
};

class CViewportShaderParameterProvider
    : public CViewportShaderParameterProviderBase<CViewportShaderParameterProvider, CShaderParameterIndirectTexture> {};
FC4_SIZE(CViewportShaderParameterProvider, 0x700);
