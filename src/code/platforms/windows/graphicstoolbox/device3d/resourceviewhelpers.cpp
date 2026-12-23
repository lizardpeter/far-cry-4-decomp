#include "code/platforms/windows/graphicstoolbox/device3d/resourceviewhelpers.h"

// This and its neighbours have no source path or line in the original's MAP: the file name is ours, the order the
// linker's.
namespace ResourceViewHelpers {
// 180178150
bool GetTextureDimensionInfo(ID3D11Resource* resource, bool isCubeMap, STextureDimensionInfo& info) {
    info.m_isCubeMap = isCubeMap;
    D3D11_RESOURCE_DIMENSION dimension;
    resource->GetType(&dimension);
    if (dimension == D3D11_RESOURCE_DIMENSION_TEXTURE1D) {
        D3D11_TEXTURE1D_DESC desc;
        static_cast<ID3D11Texture1D*>(resource)->GetDesc(&desc);
        info.m_dimension = STextureDimensionInfo::Texture1D;
        info.m_arraySize = desc.ArraySize;
        info.m_isMultiSampled = false;
        return true;
    }
    if (dimension == D3D11_RESOURCE_DIMENSION_TEXTURE2D) {
        D3D11_TEXTURE2D_DESC desc;
        static_cast<ID3D11Texture2D*>(resource)->GetDesc(&desc);
        info.m_dimension = STextureDimensionInfo::Texture2D;
        info.m_isMultiSampled = desc.SampleDesc.Count > 1;
        info.m_arraySize = desc.ArraySize;
        return true;
    }
    if (dimension == D3D11_RESOURCE_DIMENSION_TEXTURE3D) {
        D3D11_TEXTURE3D_DESC desc;
        static_cast<ID3D11Texture3D*>(resource)->GetDesc(&desc);
        info.m_dimension = STextureDimensionInfo::Texture3D;
        info.m_arraySize = 1;
        info.m_isMultiSampled = false;
        return true;
    }
    return false;
}

// 180178220
void FillSRVDesc(const STextureResourceViewData& data, D3D_SRV_DIMENSION dimension,
                 D3D11_SHADER_RESOURCE_VIEW_DESC& desc) {
    desc.ViewDimension = dimension;
    desc.Format = data.m_format;
    switch (dimension) {
        case D3D11_SRV_DIMENSION_TEXTURE1D:
        case D3D11_SRV_DIMENSION_TEXTURE2D:
        case D3D11_SRV_DIMENSION_TEXTURECUBE:
            desc.Texture2D.MostDetailedMip = data.m_mipLevel;
            desc.Texture2D.MipLevels = data.m_mipCount ? data.m_mipCount : ~0u;
            break;
        case D3D11_SRV_DIMENSION_TEXTURE1DARRAY:
        case D3D11_SRV_DIMENSION_TEXTURE2DARRAY:
        case D3D11_SRV_DIMENSION_TEXTURECUBEARRAY:
            desc.Texture2DArray.MostDetailedMip = data.m_mipLevel;
            desc.Texture2DArray.MipLevels = data.m_mipCount ? data.m_mipCount : ~0u;
            desc.Texture2DArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DArray.ArraySize = data.m_sliceCount;
            break;
        case D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY:
            desc.Texture2DMSArray.FirstArraySlice = data.m_firstSlice;
            desc.Texture2DMSArray.ArraySize = data.m_sliceCount;
            break;
        case D3D11_SRV_DIMENSION_TEXTURE3D:
            desc.Texture3D.MostDetailedMip = data.m_mipLevel;
            desc.Texture3D.MipLevels = data.m_mipCount ? data.m_mipCount : ~0u;
            break;
        default: break;
    }
}
}  // namespace ResourceViewHelpers
