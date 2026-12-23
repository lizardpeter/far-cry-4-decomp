// CRenderConfig, partial: what the device reads. Offsets from its RegisterProperties (18014ADE0).
#pragma once
#include "code/core/containers/string.h"

class CRenderConfig {
public:
    uint32 GetResolutionX() const;
    uint32 GetResolutionY() const;
    uint32 GetWindowResolutionX() const;
    uint32 GetWindowResolutionY() const;
    void UpdateLimitsQuality(const ndStringBase<char>& limits);

    unsigned char unk_0[0x28];
    uint32 m_startFullscreen;
    uint32 m_useD3D11;
    uint32 m_borderless;
    uint32 m_vsync;            // "VSync": number of vsync intervals, 0 for off
    uint32 m_vsyncTearWindow;  // "VSyncWindow", percentage; only the Xbox 360 device uses it
    uint32 m_vsyncMode;        // "VSyncMode"; not in the Xbox 360 build
    uint32 m_refreshRate;
    unsigned char unk_44[0x114 - 0x44];
    uint32 m_GPUMaxBufferedFrames;  // read by CGPUTiming, not by the device
    unsigned char unk_118[0x1bc - 0x118];
    bool m_useTrippleBuffering;  // "UseTrippleBuffering" [sic]

protected:
    FC4_EXTERN_MEMBER CRenderConfig* ms_instance;

public:
    __forceinline static CRenderConfig* GetInstance() { return ms_instance; }
};
FC4_OFFSET(CRenderConfig, m_startFullscreen, 0x28);
FC4_OFFSET(CRenderConfig, m_borderless, 0x30);
FC4_OFFSET(CRenderConfig, m_refreshRate, 0x40);
FC4_OFFSET(CRenderConfig, m_GPUMaxBufferedFrames, 0x114);
FC4_OFFSET(CRenderConfig, m_useTrippleBuffering, 0x1bc);
