#include "input/moments.h"
#include "code/engineservices/timer/timer.h"
#include "input/pad_thread.h"
#include "input/raw_input.h"

static struct {
    bool isDown[RawInput::CODE_COUNT];  // at the start of the frame, by the events
    _XINPUT_GAMEPAD pad;
    long long nextEvent, nextPad;
    unsigned int frame;  // of the timer
    unsigned int count;
    InputMoment moments[MAX_INPUT_MOMENTS];
} s_past;
static bool s_shownKeys[RawInput::CODE_COUNT];
static _XINPUT_GAMEPAD s_shownPad;
static bool s_isShowing;

void ForgetInputMoments() {
    s_past.nextEvent = RawInput::GetSeenEventCount();
    s_past.count = 0;
    for (unsigned int code = 0; code < RawInput::CODE_COUNT; ++code)
        s_past.isDown[code] = RawInput::GetSeenChanges(code) & 1;
}

static void Apply(const InputMoment& moment, bool* isDown, _XINPUT_GAMEPAD& pad) {
    if (moment.code == PAD)
        pad = moment.pad;
    else
        isDown[moment.code] = moment.isDown;
}

static void Add(const InputMoment& moment) {
    if (s_past.count == MAX_INPUT_MOMENTS) {  // a very long frame; the oldest one is as if it had been before
        Apply(s_past.moments[0], s_past.isDown, s_past.pad);
        memmove(s_past.moments, s_past.moments + 1, sizeof(InputMoment) * --s_past.count);
    }
    s_past.moments[s_past.count++] = moment;
}

void NoteInputMoments() {
    const unsigned int frame = CTimer::GetInstance()->GetFrameCounter();
    if (s_past.frame == frame)
        return;
    s_past.frame = frame;
    // what the last frame's lead to is where this one starts
    for (unsigned int i = 0; i < s_past.count; ++i)
        Apply(s_past.moments[i], s_past.isDown, s_past.pad);
    s_past.count = 0;

    const long long events = RawInput::GetSeenEventCount(), pads = PadThread::GetSampleCount();
    if (events - s_past.nextEvent >= RawInput::EVENT_CAPACITY)
        return ForgetInputMoments();
    if (pads - s_past.nextPad >= PadThread::SAMPLE_CAPACITY)
        s_past.nextPad = pads - 1;
    RawInput::Event event;
    PadThread::Sample sample;
    bool hasEvent = false, hasSample = false;
    for (;;) {  // both, by their times
        while (!hasEvent && s_past.nextEvent < events) {
            if (!RawInput::GetEvent(s_past.nextEvent++, event))
                return ForgetInputMoments();
            hasEvent = event.code < RawInput::CODE_COUNT;
        }
        if (!hasSample && s_past.nextPad < pads)
            hasSample = PadThread::GetSample(s_past.nextPad++, sample);
        if (hasEvent && (!hasSample || event.time <= sample.time)) {
            Add({GetShareOfFrame(event.time), event.code, event.isDown, {}});
            hasEvent = false;
        } else if (hasSample) {
            Add({GetShareOfFrame(sample.time), PAD, false, sample.pad});
            hasSample = false;
        } else if (s_past.nextEvent >= events && s_past.nextPad >= pads) {
            return;
        }
    }
}

const InputMoment* GetInputMoments(unsigned int& count) {
    count = s_past.frame == CTimer::GetInstance()->GetFrameCounter() ? s_past.count : 0;
    return s_past.moments;
}

void ShowInputAfter(unsigned int moments) {
    s_isShowing = true;
    memcpy(s_shownKeys, s_past.isDown, sizeof(s_shownKeys));
    s_shownPad = s_past.pad;
    for (unsigned int i = 0; i < moments; ++i)
        Apply(s_past.moments[i], s_shownKeys, s_shownPad);
}

void ShowInputOfFrame() { s_isShowing = false; }
void ShowInputAgain() { s_isShowing = true; }
const bool* GetShownKeys() { return s_isShowing ? s_shownKeys : nullptr; }
const _XINPUT_GAMEPAD* GetShownPad() { return s_isShowing ? &s_shownPad : nullptr; }
