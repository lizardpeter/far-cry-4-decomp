// XInput 9.1.0 (partial). Our file: declared by hand, so that no Windows SDK is needed.
#pragma once
#include "fc4.h"

struct _XINPUT_GAMEPAD {
    unsigned short wButtons;
    unsigned char bLeftTrigger, bRightTrigger;
    short sThumbLX, sThumbLY, sThumbRX, sThumbRY;
};
struct _XINPUT_STATE {
    uint32 dwPacketNumber;
    _XINPUT_GAMEPAD Gamepad;
};
struct _XINPUT_VIBRATION {
    unsigned short wLeftMotorSpeed, wRightMotorSpeed;
};
struct _XINPUT_CAPABILITIES {
    unsigned char Type, SubType;
    unsigned short Flags;
    _XINPUT_GAMEPAD Gamepad;
    _XINPUT_VIBRATION Vibration;
};
FC4_SIZE(_XINPUT_STATE, 0x10);
FC4_SIZE(_XINPUT_CAPABILITIES, 0x14);

extern "C" uint32 XInputGetState(uint32 user, _XINPUT_STATE* state);  // the original links thunks
extern "C" uint32 XInputSetState(uint32 user, _XINPUT_VIBRATION* vibration);
extern "C" uint32 XInputGetCapabilities(uint32 user, uint32 flags, _XINPUT_CAPABILITIES* capabilities);

enum { XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE = 7849, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE = 8689,
       XINPUT_GAMEPAD_TRIGGER_THRESHOLD = 30 };
