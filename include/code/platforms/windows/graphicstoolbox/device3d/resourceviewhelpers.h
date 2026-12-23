#pragma once
#include "code/graphicstoolbox/device3d/texture.h"

struct STextureDimensionInfo {
    enum Enum { Unknown, Texture1D, Texture2D, Texture3D } m_dimension;  // our names
    unsigned int m_arraySize;
    bool m_isMultiSampled;
    bool m_isCubeMap;
};
FC4_SIZE(STextureDimensionInfo, 0xc);

namespace ResourceViewHelpers {
// False for anything but a texture.
bool GetTextureDimensionInfo(ID3D11Resource* resource, bool isCubeMap, STextureDimensionInfo& info);
void FillSRVDesc(const STextureResourceViewData& data, D3D_SRV_DIMENSION dimension, D3D11_SHADER_RESOURCE_VIEW_DESC& desc);
}  // namespace ResourceViewHelpers
