// CViewportCache: a copy of each terminal's camera and size, taken once a frame.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/math/vector.h"

class CControlCamera;

class CViewportCache {
public:
    const CControlCamera& GetControlCamera(int index) const;
    const ndVec_tpl<float, 2>& GetViewportSize(int index) const;

private:
    friend class CTerminalManager;
    void Update();

    struct SViewport {  // our names
        alignas(16) unsigned char m_camera[0x420];  // CControlCamera
        ndVec_tpl<float, 2> m_size;
    };
    ndVector<SViewport> m_viewports;

    static __forceinline void CheckLayout() { FC4_SIZE(SViewport, 0x430); }
};
FC4_SIZE(CViewportCache, 0x10);
