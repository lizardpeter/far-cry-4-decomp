// P0158, P0160. When, within the time that a frame stands for, a key or button went down or up.
//
// A frame simulates the time from the clock's last reading to this one, and the input is read right after the clock. So
// everything that the frame sees for the first time happened in just that time, and a share of it says when: 0 is its
// start, 1 its end. The original takes what is down at the end for the whole of it.
#pragma once

float GetShareOfFrame(long long ticks);  // of a time as RawInput::Event has it; the nearest end for one outside (timer.cpp)

// --- the keyboard, for controls that are made of keys (directinputkeyboard.cpp)
struct KeyMoment {
    float share;
    unsigned char key;  // DIK code
    bool isDown;
};
enum { MAX_KEY_MOMENTS = 32 };
const KeyMoment* GetKeyMoments(unsigned int& count);  // this frame's, in order

// From here on the keyboard's controls read as they were at the frame's start and after its first `moments`...
void ShowKeysAfter(unsigned int moments);
void ShowKeysOfFrame();  // ... until this. Only for asking a control directly: the mapper keeps the values it gives.

// --- the player's move input
struct MoveMoment {
    float share;    // it lasts from here to the next one, or to the frame's end
    float axis[2];  // forward and right, as the signal carries them
};
// How the signal `move` went in this frame. `sent` is what the controller sent for the frame as a whole. No more than one
// if it didn't change, or doesn't come from keys. (inputcontroller.cpp)
struct MoveInput {
    unsigned int frame, count;
    float sent[2];
    MoveMoment moments[MAX_KEY_MOMENTS + 1];
};
extern MoveInput g_moveInput;
