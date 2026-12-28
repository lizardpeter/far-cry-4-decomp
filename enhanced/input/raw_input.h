// Raw input: what the mouse and keyboard have done, read by a thread of its own from the moment of Start.
//
// Everything here only grows, so any number of consumers can read it from any thread. Each keeps what it saw last and
// takes the difference: nothing is lost, nothing is taken twice, and no consumer disturbs another.
//
// Only what happens while a window of this program is in front counts. Times are QueryPerformanceCounter's, taken when
// the thread read the input.
#pragma once

namespace RawInput {
enum Device { MOUSE, KEYBOARD };

// The first call for a device registers it (and the very first starts the thread). False if that failed: it is then in
// the log, and the device stays silent for good, because there is no other source.
bool Start(Device device);

// --- movement
struct Motion {
    long long x, y;  // mouse counts since the start, all mice together; pixels for a device that reports positions
    long long time;  // of the newest movement
};
Motion GetMotion();

// What the simulation's look input has taken so far, set once a frame (DirectInputMouse::UpdateDeviceState). While
// `isTaking`, the movement it hasn't seen yet is GetMotion() minus this. Not to be used while it is false: the mouse is
// then a menu's, or another program's.
struct GameMotion {
    Motion taken;
    bool isTaking;
};
GameMotion GetGameMotion();
void SetGameMotion(const GameMotion& motion);  // for that function only; the game's thread

// --- what the simulation has seen
// A tick of a fixed length stands for a time of its own, and sees what had happened by the end of that and no more. Without
// ticks everything that has come is seen. For the game's thread: CTimer::Update says up to when, then the devices ask.
constexpr long long EVERYTHING = 0x7FFFFFFFFFFFFFFF;
void SeeUntil(long long time);
Motion GetSeenMotion();
long long GetSeenWheel();
long long GetSeenEventCount();
unsigned int GetSeenChanges(unsigned int code);

// Where the events start that came since SetGameMotion before the last one: a press that the simulation sees for the first
// time in this frame is not older. The game's thread.
long long GetFirstEventOfFrame();

long long GetWheel();  // 120 is one notch away from the user

// --- keys and buttons
// A key's code is its scan code, plus 0x80 with the E0 prefix: DirectInput's DIK codes. Pause is 0xC5, Print Screen 0xB7.
enum { BUTTON_LEFT = 0x100, BUTTON_RIGHT, BUTTON_MIDDLE, BUTTON_X1, BUTTON_X2, CODE_COUNT };
// The buttons are the physical ones: which is primary is for the consumer to ask (GetSystemMetrics(SM_SWAPBUTTON)).

// How often the key has gone down or up. An odd number: it is down.
unsigned int GetChanges(unsigned int code);

// One key as one consumer that looks once a frame sees it. A press and its release always show, if only for one frame.
// More than that between two looks shows as one press, so that a long frame isn't played back slowly.
struct Switch {
    unsigned int seen;  // the number of changes shown so far
    bool Next(unsigned int changes) {
        if (changes != seen)
            seen = (changes ^ seen) & 1 ? changes : changes - 1;  // an even number of changes: one of them now, one left
        return seen & 1;
    }
};

void ReadKeyboard(Switch* history, unsigned char* keys);  // all 256 scan codes, as seen

// Keys whose release was missed (on the lock screen, for one) are released. Call it when the game gets its focus back.
void Resync();

// --- the same, in order and with times
struct Event {
    long long time;
    unsigned short code;   // WHEEL, or as above
    bool isDown;
    int wheel;             // for WHEEL
    long long x, y;        // Motion's counts at that time, with those of the same report
};
enum { WHEEL = CODE_COUNT, EVENT_CAPACITY = 1024 };
long long GetEventCount();                    // since the start; the newest is number GetEventCount() - 1
bool GetEvent(long long number, Event& out);  // false if it is one of the last EVENT_CAPACITY no more, or not there yet
bool GetSeenEvent(long long number, Event& out);  // or not seen yet
}  // namespace RawInput
