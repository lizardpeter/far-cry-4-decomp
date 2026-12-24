// CEngineServices, as far as the frame loop needs it.
#pragma once
#include "code/core/basic/singleton.h"
#include "external/gear/shears/ltsync.h"

class CEngineServices {
    FC4_SINGLETON(CEngineServices)
    void Update(bool updateScripts);  // the clock, input, scripts and file requests
    bool IsShearsThread();
    bool IsEngineThread();
    void CheckEngineThread();  // empty in this build
    __forceinline Gear::Shears::LTSync::WaitOnFiberMode GetWaitOnFiberMode() const { return m_waitOnFiberMode; }  // our name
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
    Gear::Shears::LTSync::WaitOnFiberMode m_waitOnFiberMode;  // our name
};
struct CEngineServicesLayout {
    FC4_OFFSET(CEngineServices, m_prodToolMode, 0xCE);
    FC4_OFFSET(CEngineServices, m_waitOnFiberMode, 0xD0);
};
