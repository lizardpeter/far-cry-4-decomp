#include "code/core/basic/recreatableresource.h"
#include "code/core/mem/dunianew.h"
#include "code/graphicstoolbox/device3d/occlusiontest.h"
#include "code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.h"

namespace Device3D {
class COcclusionQuery : public IOcclusionTest, public CRecreatableResource {
public:
    DUNIA_NEW

    __forceinline COcclusionQuery()
        : m_refcount(1), m_sampleCount(1), unk_1d(true), unk_1e(false), m_isBegun(false), m_isIssued(false) {}

    void AddRef() override;
    void Release() override;
    bool Begin(IDeviceObject& device, EOcclusionQuery query) override;
    void End(IDeviceObject& device, EOcclusionQuery query) override;
    bool GetResult(uint32& visiblePixels, bool wait) override;
    bool IsFullyIssued() const override;

protected:
    virtual bool Initialize();
    ~COcclusionQuery() override;

    friend IOcclusionTest* CreateOcclusionTest(EOcclusionType type);

    uint32 m_refcount;            // not interlocked
    unsigned char m_sampleCount;  // of the target it was begun on: the query counts samples
    bool unk_1d;
    bool unk_1e;
    com_ptr<ID3D11Query> m_query;
    bool m_isBegun;
    bool m_isIssued;  // ended, and its result not read yet

private:
    IResourceRecreator* CreateResourceRecreator() override { return nullptr; }
    void DestroyResource() override {}

    friend struct OcclusionQueryLayout;
};
struct OcclusionQueryLayout {  // ours
    FC4_OFFSET(COcclusionQuery, m_refcount, 0x18);
    FC4_OFFSET(COcclusionQuery, m_query, 0x20);
    FC4_OFFSET(COcclusionQuery, m_isIssued, 0x29);
    FC4_SIZE(COcclusionQuery, 0x30);
};

COcclusionQuery::~COcclusionQuery() {}
void COcclusionQuery::AddRef() { ++m_refcount; }
bool COcclusionQuery::IsFullyIssued() const { return m_isIssued; }

// 1801780D0
void ReleaseOcclusionTest(IOcclusionTest* test, EOcclusionType) {
    if (test)
        test->Release();
}

// 1801780F0  code/platforms/xenon/graphicstoolbox/device3d/occlusiontestnative.cpp:106 on the Xbox 360, as the rest
void COcclusionQuery::Release() {
    if (--m_refcount == 0)
        delete this;
}

// 180178110
void COcclusionQuery::End(IDeviceObject& device, EOcclusionQuery query) {
    if (query == EOcclusionQuery_Issue) {
        device.GetD3D11DeviceContext()->End(m_query);
        m_isBegun = false;
        m_isIssued = true;
    }
}

// 18017A2C0
bool COcclusionQuery::Begin(IDeviceObject& device, EOcclusionQuery query) {
    if (query == EOcclusionQuery_Use) {
        uint32 visiblePixels = 0;
        // drawn until the result is there
        return GetResult(visiblePixels, false) ? visiblePixels != 0 : true;
    }
    if (m_isIssued) {
        // An unread result is waited for, and dropped
        uint32 visiblePixels;
        GetResult(visiblePixels, true);
        m_isIssued = false;
    }
    if (!m_isBegun) {
        device.GetD3D11DeviceContext()->Begin(m_query);
        m_sampleCount = CRenderDevice::GetInstance()->GetNumberOfSamples();
        m_isBegun = true;
    }
    return true;
}

// 18017A360
bool COcclusionQuery::GetResult(uint32& visiblePixels, bool wait) {
    if (!m_isIssued) {
        visiblePixels = 0;
        return false;
    }
    unsigned int flags = 1;  // D3D11_ASYNC_GETDATA_DONOTFLUSH, for the first try
    do {
        uint64 samples;
        const HRESULT result =
            CRenderDevice::GetInstance()->GetD3D11ImmediateDeviceContext()->GetData(m_query, &samples, sizeof(samples), flags);
        if (result == 1) {  // S_FALSE: not yet
            if (!wait)
                return false;
            flags = 0;
        } else if (result >= 0) {
            visiblePixels = static_cast<uint32>(samples);
            visiblePixels = visiblePixels / m_sampleCount + (visiblePixels % m_sampleCount != 0);
            m_isIssued = false;
            return true;
        } else if (static_cast<uint32>(result) == 0x887a0005) {  // DXGI_ERROR_DEVICE_REMOVED
            return false;
        }
    } while (wait);
    return false;
}

// 18017DB10
IOcclusionTest* CreateOcclusionTest(EOcclusionType type) {
    if (type == EOcclusion_Conditional)
        return nullptr;
    COcclusionQuery* query = new COcclusionQuery;
    if (query->Initialize())
        return query;
    query->Release();
    return nullptr;
}

// 18017DBA0
bool COcclusionQuery::Initialize() {
    D3D11_QUERY_DESC desc;
    desc.Query = D3D11_QUERY_OCCLUSION;
    desc.MiscFlags = 0;
    CRenderDevice::GetInstance()->GetD3D11Device()->CreateQuery(&desc, m_query.GetForInit());
    return m_query != nullptr;
}
}  // namespace Device3D
