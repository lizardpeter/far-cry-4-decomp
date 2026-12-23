// CRenderCaps, partial: the display modes and multisampling the machine has, found at startup.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/mem/dunianew.h"

class CPlatformContext;
class CRenderCapsDisplayMode;
class CRenderCapsMultiSamplingType;

class CRenderCapsBase {
public:
    // The deleting destructor, under the PDB's name for it; the destructor itself is only inlined.
    virtual void* __vecDelDtor(unsigned int flags) __asm__("??_ECRenderCapsBase@@UEAAPEAXI@Z");
    virtual void FetchCaps();
    virtual void GetAvailableResolutions(ndVector<CRenderCapsDisplayMode>& modes,
                                         bool (*filter)(const CRenderCapsDisplayMode&));
    virtual void GetAvailableMultiSampleTypes(ndVector<CRenderCapsMultiSamplingType>& types, bool all);
    virtual bool GetDisplayModeForResolution(CRenderCapsDisplayMode& mode, uint32 width, uint32 height);
};

class CRenderCaps : public CRenderCapsBase {
public:
    DUNIA_NEW

    __forceinline CRenderCaps()
        : m_displayModeCount(0), m_aspectRatios{5.0f / 4.0f, 4.0f / 3.0f, 16.0f / 10.0f, 16.0f / 9.0f, 7.0f / 3.0f} {
        for (auto& list : m_lists) {
            list.m_data = nullptr;
            list.m_size = 0;
            list.m_capacity = 0;
        }
    }
    void* __vecDelDtor(unsigned int flags) override __asm__("??_ECRenderCaps@@MEAAPEAXI@Z");
    void GetAvailableResolutions(ndVector<CRenderCapsDisplayMode>& modes,
                                 bool (*filter)(const CRenderCapsDisplayMode&)) override;
    void GetAvailableMultiSampleTypes(ndVector<CRenderCapsMultiSamplingType>& types, bool all) override;
    bool GetDisplayModeForResolution(CRenderCapsDisplayMode& mode, uint32 width, uint32 height) override;
    using CRenderCapsBase::FetchCaps;
    virtual void FetchCaps(const CPlatformContext& context);

    // The desktop's size, found at startup.
    __forceinline static unsigned int GetMonitorResolutionX() { return ms_monitorResolutionX; }  // our names
    __forceinline static unsigned int GetMonitorResolutionY() { return ms_monitorResolutionY; }
    __forceinline static void SetInstance(CRenderCaps* caps) { ms_instance = caps; }
    __forceinline static CRenderCaps* GetInstance() { return ms_instance; }

private:
    struct {  // ndVectors of modes and of sample types
        void* m_data;
        uint32 m_size, m_capacity;
    } m_lists[4];
    uint32 m_displayModeCount;  // a guess
    float m_aspectRatios[5];

protected:
    FC4_EXTERN_MEMBER CRenderCaps* ms_instance;
    FC4_EXTERN_MEMBER unsigned int ms_monitorResolutionX;
    FC4_EXTERN_MEMBER unsigned int ms_monitorResolutionY;
};
FC4_SIZE(CRenderCaps, 0x60);
