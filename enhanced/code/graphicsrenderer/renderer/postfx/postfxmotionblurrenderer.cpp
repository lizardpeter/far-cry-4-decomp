#include "runtime/enhanced.h"
#include "tick/tick.h"

class IShaderParameterProvider;
class CScenePostFxMotionBlur;
class CIndirectTexture;
struct SPostFxParameters;

class CPostFxMotionBlurRenderer {
public:
    static IShaderParameterProvider* CreateParametersProvider_Apply(const SPostFxParameters& parameters, const CScenePostFxMotionBlur& blur,
                                                                    CIndirectTexture* first, CIndirectTexture* second);
};

FC4_ORIGINAL(IShaderParameterProvider*, OriginalCreateParametersProvider,
             "?CreateParametersProvider_Apply@CPostFxMotionBlurRenderer@@SAPEAVIShaderParameterProvider@@AEBUSPostFxParameters@@"
             "AEBVCScenePostFxMotionBlur@@PEAVCIndirectTexture@@2@Z",
             const SPostFxParameters&, const CScenePostFxMotionBlur&, CIndirectTexture*, CIndirectTexture*);

// P0169. 180295100
// The blur is made from how far things got since the last frame that was drawn, so the time it is told is that one's, not a tick's.
IShaderParameterProvider* CPostFxMotionBlurRenderer::CreateParametersProvider_Apply(const SPostFxParameters& parameters,
                                                                                   const CScenePostFxMotionBlur& blur, CIndirectTexture* first,
                                                                                   CIndirectTexture* second) {
    IShaderParameterProvider* provider = OriginalCreateParametersProvider(parameters, blur, first, second);
    float length;
    if (provider && Ticks::GetDrawnLength(length))
        *reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(provider) + 0x210) = length;
    return provider;
}
