#include "code/graphicstoolbox/device3d/surface.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
CSurface* InvalidSurfaceHandle = nullptr;

// 18017DD40
CSurface::CSurface()
    : m_level(0), m_arraySlice(~0u), m_isReadOnly(false), m_texture(nullptr), m_nativeResource(nullptr) {}

// Inlined in the deleting destructor, 18018F6A0
CSurface::~CSurface() {
    if (m_texture) {
        m_texture->Release();
        m_texture = nullptr;
    }
}

// 18017AC10
void CSurface::Initialize(unsigned int width, unsigned int height, SurfaceFormat::Enum format, bool,
                          MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality, bool) {
    m_texture = CreateTexture(width, height, 1, format, true, false, multiSampleType, multiSampleQuality, true, 2, 1,
                              false, ~0u, false);
    if (m_texture) {
        m_level = 0;
        m_arraySlice = ~0u;
        m_nativeResource = m_texture->m_nativeResource;
    }
}

// 18017DD70
void CSurface::GetSize(unsigned int& width, unsigned int& height) {  // of the texture's first level
    D3D11_TEXTURE2D_DESC desc;
    m_texture->GetNativeTexture()->GetDesc(&desc);
    width = desc.Width;
    height = desc.Height;
}

// 180180DA0
CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, unsigned int level) {
    CSmartPtr<CSurface> surface(new CSurface);
    surface->m_texture = texture;
    surface->m_level = level;
    surface->m_arraySlice = ~0u;
    texture->AddRef();
    surface->m_nativeResource = texture->m_nativeResource;
    if (!surface->m_nativeResource)
        return CSmartPtr<CSurface>(InvalidSurfaceHandle);
    return surface;
}

// 180180E50
CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, unsigned int level, bool readOnly) {
    CSmartPtr<CSurface> surface(new CSurface);
    surface->m_texture = texture;
    surface->m_level = level;
    surface->m_arraySlice = ~0u;
    surface->m_isReadOnly = readOnly;
    texture->AddRef();
    surface->m_nativeResource = texture->m_nativeResource;
    if (!surface->m_nativeResource)
        return CSmartPtr<CSurface>(InvalidSurfaceHandle);
    return surface;
}

// 180180F10
CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, CubeMapFace::Enum face, unsigned int level) {
    CSmartPtr<CSurface> surface(new CSurface);
    surface->m_texture = texture;
    surface->m_level = level;
    surface->m_arraySlice = face;
    texture->AddRef();
    surface->m_nativeResource = texture->m_nativeResource;
    if (!surface->m_nativeResource)
        return CSmartPtr<CSurface>(InvalidSurfaceHandle);
    return surface;
}

// 18018B160
ID3D11RenderTargetView* CSurface::GetRenderTargetView() const {
    STextureResourceViewData data;
    data.m_format = nativeSurfaceFormat[m_texture->m_format];
    data.m_mipLevel = m_level;
    data.m_mipCount = 0;
    data.m_firstSlice = m_arraySlice != ~0u ? m_arraySlice : m_texture->GetFirstSlice();
    data.m_sliceCount = 1;
    data.m_isReadOnly = false;
    return m_texture->GetRenderTargetView(data);
}
}  // namespace Device3D

// 18017A0F0
ID3D11Texture2D* CSurfaceHelpers::GetNativeResource(CSmartPtr<Device3D::CSurface> surface) {
    if (surface.Get() == Device3D::InvalidSurfaceHandle || !surface->m_texture)
        return nullptr;
    return surface->m_texture->GetNativeTexture();
}
