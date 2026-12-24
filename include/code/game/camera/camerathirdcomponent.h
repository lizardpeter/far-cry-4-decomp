// code/game/camera/camerathirdcomponent.h (partial): a camera behind the player.
#pragma once
#include "code/game/pawn/pawninputlistener.h"

class CActionValue;

// What the listener changes in it, by PC offsets: the members between aren't known. Names by their use.
struct SCameraThirdInput {
    char unk_0[0xE8];
    float m_distance;
    float m_yawSpeed;  // degrees a second, for the mouse too
    float m_pitchSpeed;
    float m_yaw;
    float m_pitch;
    bool m_freeLook;
    bool m_freeLookChanged;
    bool m_lookReceived;
};
FC4_OFFSET(SCameraThirdInput, m_lookReceived, 0xFE);

class CCameraThirdInputListener : public ITerminalInputListener {
public:
    virtual void Execute(const CActionValue& actionValue, SContext& context);

    char unk_8[0x10];
    SCameraThirdInput* m_camera;  // a CCameraThirdComponent
};
FC4_OFFSET(CCameraThirdInputListener, m_camera, 0x18);
