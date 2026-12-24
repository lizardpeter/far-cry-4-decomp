// The getters. CTerminalImpl and what sets a terminal up aren't reconstructed yet.
#include "code/engine/terminal/terminal.h"

// 1807FF820  code/engine/terminal/terminal.cpp:528
TEntityHandle<CEntity> CTerminal::GetPlayer() const { return _pImpl->m_player; }

// 180806300  code/engine/terminal/terminal.cpp:546
EntityId CTerminal::GetCameraEntityId() const { return _pImpl->m_cameraMonitor.InlineGetCameraId(); }

// 1807FEF30  code/engine/terminal/terminal.cpp:552
CInputController& CTerminal::GetInputController() { return InputController(); }

// 1807FEF40  code/engine/terminal/terminal.cpp:568
unsigned char CTerminal::GetTerminalIndex() const { return _pImpl->m_index; }

// 1807FEF50  code/engine/terminal/terminal.cpp:610
CTerminalCameraMonitor& CTerminal::GetTerminalCameraMonitor() { return _pImpl->m_cameraMonitor; }

// 180801B80  code/engine/terminal/terminal.cpp:675
bool CTerminal::HasInputListener(const ITerminalInputListener* listener) const {
    for (uint32 i = 0; i < _pImpl->m_inputListeners.Size(); i++) {
        if (_pImpl->m_inputListeners[i].m_listener == listener)
            return true;
    }
    return false;
}

// 1807FEF80  code/engine/terminal/terminal.cpp:720
CSceneObjectHandle<CSceneViewport> CTerminal::GetViewportHandle() const { return _pImpl->m_viewport; }

// 1807FEF90  code/engine/terminal/terminal.cpp:726
CSceneViewportID CTerminal::GetSceneViewportID() const { return _pImpl->m_viewportId; }
