// CSurface: one mip level (and one face or slice) of a texture, as a render target or depth-stencil. Counted
// atomically, unlike the other resources' callers it is passed around in a CSmartPtr.
#pragma once
#include "code/core/basic/smartptr.h"
#include "code/core/mem/dunianew.h"
#include "code/graphicstoolbox/device3d/device3denum.h"

struct ID3D11Resource;
struct ID3D11Texture2D;
struct ID3D11RenderTargetView;

namespace Device3D {
class CTexture;

class CSurface : public CAtomicRefCounted {
public:
    DUNIA_NEW

    CSurface();
    virtual ~CSurface();

    // Creates a texture for the surface alone. Leaves it empty when that fails.
    void Initialize(unsigned int width, unsigned int height, SurfaceFormat::Enum format, bool useAsDepthStencil,
                    MultiSampleType::Enum multiSampleType, unsigned int multiSampleQuality, bool useAsUnorderedAccess);
    void GetSize(unsigned int& width, unsigned int& height);
    ID3D11RenderTargetView* GetRenderTargetView() const;

    unsigned int m_level;
    unsigned int m_arraySlice;  // or the cube face; ~0 for the texture's own slice
    bool m_isReadOnly;          // binds the read-only depth-stencil view
    CTexture* m_texture;        // one reference
    ID3D11Resource* m_nativeResource;
};
FC4_OFFSET(CSurface, m_level, 0x10);
FC4_OFFSET(CSurface, m_isReadOnly, 0x18);
FC4_OFFSET(CSurface, m_texture, 0x20);
FC4_SIZE(CSurface, 0x30);

// A null CSmartPtr<CSurface>, which the original defines in every source file that includes this. A plain pointer here:
// it is never written.
extern CSurface* InvalidSurfaceHandle __asm__("InvalidSurfaceHandle");

CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, unsigned int level);
CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, unsigned int level, bool readOnly);
CSmartPtr<CSurface> CreateSurfaceFromTexture(CTexture* texture, CubeMapFace::Enum face, unsigned int level);
}  // namespace Device3D

class CSurfaceHelpers {
public:
    static ID3D11Texture2D* GetNativeResource(CSmartPtr<Device3D::CSurface> surface);
};
