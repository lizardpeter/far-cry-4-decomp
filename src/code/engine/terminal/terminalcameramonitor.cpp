// Which camera is current. Changing it isn't reconstructed yet.
#include "code/engine/terminal/terminalcameramonitor.h"
#include "code/engine/entity/component/cameracomponent.h"

// 1807FEFA0  code/engine/terminal/terminalcameramonitor.cpp:410
void CTerminalCameraMonitor::LockCamera() { m_isLocked = true; }

// 1807FEFB0  code/engine/terminal/terminalcameramonitor.cpp:416
void CTerminalCameraMonitor::UnlockCamera() { m_isLocked = false; }

// 180806570  code/engine/terminal/terminalcameramonitor.cpp:422
CCameraComponent* CTerminalCameraMonitor::GetCamera() {
    if (const SCameraInstance* instance = GetInstance()) {
        const CEntity* entity = instance->m_camera.GetPtr();
        if (entity && !entity->IsGarbage())
            return entity->GetComponent<CCameraComponent>();
    }
    return nullptr;
}

// 180801BB0  code/engine/terminal/terminalcameramonitor.cpp:432
EntityId CTerminalCameraMonitor::GetCameraId() const { return InlineGetCameraId(); }

// 180801BF0  code/engine/terminal/terminalcameramonitor.cpp:442
CPathID CTerminalCameraMonitor::GetCameraArchetypeResId() const {
    const SCameraInstance* instance = GetInstance();
    return instance ? instance->m_archetypeResId : CPathID();
}
