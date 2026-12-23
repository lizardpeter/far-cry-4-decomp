// code/graphicstoolbox/config/renderconfig.h (partial)
#pragma once
#include "fc4.h"

class CRenderConfig {
public:
    static __forceinline CRenderConfig* GetInstance() { return ms_instance; }
    // Whether a wide picture is boxed into 16:9. Never across several monitors.
    uint32 IsForceWidescreenNotMultimonitor() const;

    char unk_00[0x48];
    uint32 m_forceWidescreenLetterbox;
    uint32 m_forceWidescreenFOV;          // fields of view are for 16:9 and widen with the picture
    uint32 m_overrideForceWidescreenFOV;  // no they don't
    float m_fovScaleFactor;               // the player's setting

protected:
    FC4_EXTERN_MEMBER CRenderConfig* ms_instance;
};
FC4_OFFSET(CRenderConfig, m_fovScaleFactor, 0x54);
