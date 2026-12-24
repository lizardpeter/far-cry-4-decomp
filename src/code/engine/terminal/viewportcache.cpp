#include "code/engine/terminal/viewportcache.h"

// 1808226B0  code/engine/terminal/viewportcache.cpp:22
const CControlCamera& CViewportCache::GetControlCamera(int index) const {
    return *reinterpret_cast<const CControlCamera*>(m_viewports[(long long)index].m_camera);
}

// 1808226C0  code/engine/terminal/viewportcache.cpp:27
const ndVec_tpl<float, 2>& CViewportCache::GetViewportSize(int index) const { return m_viewports[(long long)index].m_size; }
