// The game's sound: the sound library (Dare) mixes blocks of 480 frames in 5.1 and hands them to a device object. The
// original's is XAudio2 2.7, which needs the DirectX package of 2010 and falls silent for good when the speaker it began
// with is unplugged. P0131 keeps the object and what the library sees of it, and plays the blocks through WASAPI.
#include "audio/stream.h"
#include "runtime/enhanced.h"
#include "runtime/lock.h"

extern "C" {
// planes of 16-bit range to interleaved samples of 1
__declspec(dllimport) void Interleave(void* self, float* to, const float* from)
    __asm__("?InterleaveAndNormalizeFrame@XAudio2Device@Private@Dare@@AEAAXPEAMPEBM@Z");
__declspec(dllimport) void SetDone(void* event) __asm__("?SetDone@Event@SndGear@@QEAAXXZ");
__declspec(dllimport) void ResetEvent_(void* event) __asm__("?Reset@Event@SndGear@@QEAAXXZ");
__declspec(dllimport) void RemoveSink(void* notifier, int kind, void* sink) __asm__(
    "?UnRegisterNotifySink@?$BaseNotifier@V?$GearStaticVector@V?$GearStaticVector@UNotifySinkInfo@SndGear@@$03VGearNoMemContainerInterface@"
    "2@V?$TagMarker@$0A@@2@$00@SndGear@@$04VGearNoMemContainerInterface@2@V?$TagMarker@$0A@@2@$00@SndGear@@VNulLock@2@@SndGear@@"
    "QEAAXHP6AHHPEAX0@Z@Z");
}
struct SoundEngine;
extern "C" __declspec(dllimport) SoundEngine* g_engine
    __asm__("?instance@?$CDynamicSingleton@VEngine@Private@Dare@@@@0PEAVEngine@Private@Dare@@EA");

inline void* operator new(size_t, void* at) { return at; }

const unsigned int kNotThisKind = 0x8000E001;

// What a stereo speaker gets of a block's six channels: XAudio2's own proportions (0.2945 for the front, and so on; they are
// published with FAudio) times the 3.38844 that the original sets for devices with fewer than four channels. So the front
// passes as it is and everything is as loud as it was.
static const float kStereo[2][6] = {{0.99803f, 0, 0.70541f, 0.30804f, 0.85327f, 0.52367f},
                                    {0, 0.99803f, 0.70541f, 0.30804f, 0.52367f, 0.85327f}};

class SoundOutput : StreamUser {
public:
    enum { kChannels = 6, kBlocks = 3 };
    void Start(void* passed) {
        m_passed = passed;
        m_made = m_played = 0;
        m_at = 0;
        m_stream.Start(AudioStream::kSpeaker, this, nullptr, kChannels, "the game's sound");
    }
    void Stop() { m_stream.Stop(); }
    // Two blocks, 20 ms, may wait besides what waits in the device; the original had three, and XAudio2's own.
    bool Ready() {
        Lock lock(m_lock);
        return m_made - m_played < 2;
    }
    float* Next() { return m_blocks[m_made % kBlocks]; }
    void Made() {
        Lock lock(m_lock);
        if (m_made - m_played < kBlocks - 1)  // the one after it is being played
            ++m_made;
    }

private:
    void Render(float* to, int frames, int channels) override {
        {
            Lock lock(m_lock);
            for (int i = 0; i < frames; ++i, to += channels) {
                if (m_made == m_played) {
                    memset(to, 0, sizeof(float) * channels * (frames - i));
                    break;
                }
                const float* from = m_blocks[m_played % kBlocks] + m_at * kChannels;
                if (channels == kChannels)
                    memcpy(to, from, sizeof(float) * kChannels);
                else
                    for (int c = 0; c < 2; ++c) {
                        float v = 0;
                        for (int k = 0; k < kChannels; ++k)
                            v += kStereo[c][k] * from[k];
                        to[c] = v;
                    }
                if (++m_at == kSoundBlock) {
                    m_at = 0;
                    ++m_played;
                }
            }
        }
        SetDone(m_passed);  // the sound library's thread sleeps on this
    }
    void Capture(const float*, int) override {}

    AudioStream m_stream;
    SRWLOCK m_lock = {};
    void* m_passed;
    float m_blocks[kBlocks][kSoundBlock * kChannels];
    unsigned int m_made, m_played;
    int m_at;
};
alignas(16) static unsigned char g_memory[sizeof(SoundOutput)];
static SoundOutput* Output() { return (SoundOutput*)g_memory; }

// The library's list of who hears of its events 2 (it waits for a device) and 4 (it stops): at most 4 for each.
struct Sinks {
    struct {
        void* sink;
        void* more;
        uint64 on;
    } all[4];
    uint64 unknown, count;
};
static void AddSink(int event, void* sink) {
    Sinks* s = (Sinks*)((char*)g_engine + 0xE9D60) + event;
    for (uint64 i = 0; i < s->count; ++i)
        if (s->all[i].sink == sink)
            return;
    if (s->count < 4) {
        s->all[s->count] = {sink, nullptr, 1};
        ++s->count;
    }
}

// --- P0131: Dare::Private::XAudio2Device. +8 whether it runs, +18 what is told of events, +48 the event of a block played
unsigned int DeviceCreate(char* self, int kind)
    __asm__("?Create@XAudio2Device@Private@Dare@@UEAA?AW4ResultCode@@W4OutputDeviceType@23@@Z");
unsigned int DeviceCreate(char* self, int kind) {
    if (kind != 1)
        return kNotThisKind;
    AddSink(2, self + 0x18);
    AddSink(4, self + 0x18);
    (new (g_memory) SoundOutput)->Start(self + 0x48);
    *(int*)(self + 8) = 1;
    return 0;
}

unsigned int DeviceDestroy(char* self) __asm__("?Destroy@XAudio2Device@Private@Dare@@UEAA?AW4ResultCode@@XZ");
unsigned int DeviceDestroy(char* self) {
    if (*(int*)(self + 8))
        Output()->Stop();
    *(int*)(self + 8) = 0;
    char* notifier = (char*)g_engine + 0xE9D60;
    RemoveSink(notifier, 4, self + 0x18);
    RemoveSink(notifier, 2, self + 0x18);
    ResetEvent_(self + 0x48);
    return 0;
}

long DeviceReady(const char* self) __asm__("?IsReadyToReceiveFrame@XAudio2Device@Private@Dare@@UEBAJXZ");
long DeviceReady(const char* self) { return *(const int*)(self + 8) && Output()->Ready(); }

unsigned int DevicePush(char* self, const float* const* samples)
    __asm__("?PushSamplesFrame@XAudio2Device@Private@Dare@@UEAA?AW4ResultCode@@AEBVPCMFloatBuffer@DSPLib@@@Z");
unsigned int DevicePush(char* self, const float* const* samples) {
    Interleave(self, Output()->Next(), *samples);
    Output()->Made();
    return 0;
}

unsigned int DevicePushSilence(char* self) __asm__("?PushSilenceFrame@XAudio2Device@Private@Dare@@UEAA?AW4ResultCode@@XZ");
unsigned int DevicePushSilence(char* self) {
    (void)self;
    memset(Output()->Next(), 0, sizeof(float) * kSoundBlock * SoundOutput::kChannels);
    Output()->Made();
    return 0;
}
