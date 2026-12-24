// CRenderConfig, partial: what the device and the cameras read. Offsets from its RegisterProperties (18014ADE0).
#pragma once
#include "code/core/containers/string.h"

class CRenderConfig {
public:
    enum EWindowMode { FullScreen, Windowed, Borderless };  // our names
    enum EAspectRatio { AspectRatioAny, AspectRatio5_4, AspectRatio4_3, AspectRatio16_10, AspectRatio16_9, AspectRatioMultiMonitor = 6 };  // our names

    EWindowMode GetWindowMode() const;
    void SetWindowMode(EWindowMode mode);
    static __forceinline CRenderConfig* GetInstance() { return ms_instance; }
    uint32 GetResolutionX() const;
    uint32 GetResolutionY() const;
    uint32 GetWindowResolutionX() const;
    uint32 GetWindowResolutionY() const;
    void UpdateLimitsQuality(const ndStringBase<char>& limits);
    // Whether a wide picture is boxed into 16:9. Never across several monitors.
    uint32 IsForceWidescreenNotMultimonitor() const;

    unsigned char unk_0[0x20];
    uint32 m_resolutionX;
    uint32 m_resolutionY;
    uint32 m_startFullscreen;
    uint32 m_useD3D11;
    uint32 m_borderless;
    uint32 m_vsync;            // "VSync": number of vsync intervals, 0 for off
    uint32 m_vsyncTearWindow;  // "VSyncWindow", percentage; only the Xbox 360 device uses it
    uint32 m_vsyncMode;        // "VSyncMode"; not in the Xbox 360 build
    uint32 m_refreshRate;
    EAspectRatio m_aspectRatio;  // of the resolution, for the menu; 0 for the monitor's
    uint32 m_forceWidescreenLetterbox;
    uint32 m_forceWidescreenFOV;          // fields of view are for 16:9 and widen with the picture
    uint32 m_overrideForceWidescreenFOV;  // no they don't
    float m_fovScaleFactor;               // the player's setting
    unsigned char unk_58[0x78 - 0x58];
    float m_nearPassZMin;  // "NearPassZMin": of the weapon and hands
    unsigned char unk_7C[0xc8 - 0x7c];
    uint32 m_updateCullingCamera;  // "UpdateCullingCamera", "UpdateRenderCamera": 0 freezes the one while the other goes on
    uint32 m_updateRenderCamera;
    unsigned char unk_D0[0x114 - 0xd0];
    uint32 m_GPUMaxBufferedFrames;  // read by CGPUTiming, not by the device
    unsigned char unk_118[0x1bc - 0x118];
    bool m_useTrippleBuffering;  // "UseTrippleBuffering" [sic]
    unsigned char unk_1bd[0xadc - 0x1bd];
    uint32 m_use16BitDepth;  // our name: depth biases are for a 16-bit depth buffer then, not a 24-bit one

protected:
    FC4_EXTERN_MEMBER CRenderConfig* ms_instance;
};
FC4_OFFSET(CRenderConfig, m_startFullscreen, 0x28);
FC4_OFFSET(CRenderConfig, m_resolutionX, 0x20);
FC4_OFFSET(CRenderConfig, m_refreshRate, 0x40);
FC4_OFFSET(CRenderConfig, m_forceWidescreenLetterbox, 0x48);
FC4_OFFSET(CRenderConfig, m_fovScaleFactor, 0x54);
FC4_OFFSET(CRenderConfig, m_nearPassZMin, 0x78);
FC4_OFFSET(CRenderConfig, m_updateCullingCamera, 0xc8);
FC4_OFFSET(CRenderConfig, m_use16BitDepth, 0xadc);
FC4_OFFSET(CRenderConfig, m_GPUMaxBufferedFrames, 0x114);
FC4_OFFSET(CRenderConfig, m_useTrippleBuffering, 0x1bc);
