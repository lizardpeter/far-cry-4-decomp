// CEngineServices, as far as the frame loop needs it.
#pragma once
#include "code/core/basic/singleton.h"

class CEngineServices {
    FC4_SINGLETON(CEngineServices)
    void Update(bool updateScripts);  // the clock, input, scripts and file requests
    bool IsShearsThread();
    bool IsEngineThread();
    bool GetShouldLockWorkStation();
    void LockWorkStation();
    __forceinline bool IsEditorMode() const { return m_prodToolMode || m_gameEditorMode; }

private:
    friend struct CEngineServicesLayout;
    unsigned char unk_000[0xCC];
    bool m_initialized;
    bool m_shouldLockWorkStation;
    bool m_prodToolMode;
    bool m_gameEditorMode;
};
struct CEngineServicesLayout {
    FC4_OFFSET(CEngineServices, m_prodToolMode, 0xCE);
};
