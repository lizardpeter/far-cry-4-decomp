// P0158, P0160, P0162 to P0164. When, within the time that a frame stands for, a key, button or pad changed.
//
// A frame simulates the time from the clock's last reading to this one, and the input is read right after the clock. So
// everything that the frame sees for the first time happened in just that time, and a share of it says when: 0 is its
// start, 1 its end. The original takes what is down at the end for the whole of it.
#pragma once
#include "external/microsoft/xinput.h"

float GetShareOfFrame(long long ticks);  // of a time as RawInput::Event has it; the nearest end for one outside (timer.cpp)

// --- the devices (moments.cpp)
struct InputMoment {
    float share;
    unsigned short code;  // as RawInput's, or PAD
    bool isDown;
    _XINPUT_GAMEPAD pad;  // for PAD: its state from here on
};
enum { PAD = 0xFFFF, MAX_INPUT_MOMENTS = 64 };

void NoteInputMoments();   // each device calls it when it is read; the first call of a frame does it for all
void ForgetInputMoments();  // when a device is acquired: what is down now has always been
const InputMoment* GetInputMoments(unsigned int& count);  // this frame's, in order

// From here on the devices' inputs read as they were at the frame's start and after its first `moments`...
void ShowInputAfter(unsigned int moments);
void ShowInputOfFrame();  // ... until this. Only for asking a control directly: the mapper keeps the values it gives.

void ShowInputAgain();    // after ShowInputOfFrame, what was shown before it

// For the devices: null while the frame's own state is shown.
const bool* GetShownKeys();  // by RawInput's codes
const _XINPUT_GAMEPAD* GetShownPad();

// --- the bindings (inputcontroller.cpp)
enum SignalChange { SIGNAL_SENT, SIGNAL_UP, SIGNAL_DOWN };
// When in this frame a signal was sent by a press or release, or the value of one that is always sent rose from 0 or
// fell to it. False if no moment of this frame did it.
bool GetSignalShare(unsigned int signal, SignalChange change, float& share);

struct MoveMoment {
    float share;    // it lasts from here to the next one, or to the frame's end
    float axis[2];  // forward and right, as the signal carries them
};
// How the signal `move` went in this frame. `sent` is what the controller sent for the frame as a whole. No more than one
// if it didn't change.
struct MoveInput {
    unsigned int frame, count;
    float sent[2];
    MoveMoment moments[MAX_INPUT_MOMENTS + 1];
};
extern MoveInput g_moveInput;
