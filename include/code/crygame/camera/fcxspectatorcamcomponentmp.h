// code/crygame/camera/fcxspectatorcamcomponentmp.h (partial): multiplayer's camera on another player.
#pragma once
#include "code/game/pawn/pawninputlistener.h"

class CActionValue;

class CFCXSpectatorCamComponentMP {  // a CCameraComponent
public:
    char unk_0[0xE0];
    float m_currentXRotation;  // radians, to the left
    float m_currentYRotation;  // up
    float m_lookDirectionX;    // what turns them, times the speed of the settings and the frame time
    float m_lookDirectionY;
};
FC4_OFFSET(CFCXSpectatorCamComponentMP, m_lookDirectionX, 0xE8);

class CSpectatorInputListener : public ITerminalInputListener {
public:
    virtual void Execute(const CActionValue& actionValue, SContext& context);

    char unk_8[0x10];
    CFCXSpectatorCamComponentMP* m_camera;
};
FC4_OFFSET(CSpectatorInputListener, m_camera, 0x18);
