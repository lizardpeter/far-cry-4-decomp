// Voice chat: Opus at 48 kHz instead of Speex at 8 kHz, and WASAPI instead of DirectShow and XAudio2 (docs/audio.md).
//
// Storm's voice engine (its thread, every 20 ms: 182175D20) takes a microphone, a speaker, a coder and a decoder from one
// factory and knows them by their virtual functions alone. P0130 makes ours. What the engine does with them, and what
// goes over the network, stays the original's; voice_codec.h says how Opus fits in there.
#include "audio/stream.h"
#include "audio/voice_codec.h"
#include "audio/voice_gate.h"
#include "runtime/enhanced.h"
#include "runtime/lock.h"

void* __cdecl EalMemAlloc(unsigned long size, unsigned long align, unsigned long flags, int tag);
extern "C" __declspec(dllimport) int MultiByteToWideChar(unsigned int page, unsigned long flags, const char* from, int size, wchar_t* to,
                                                         int most);
const int kVoiceMemory = 0x41200000;  // the tag that Storm uses

// storm::EResult comes back through a hidden pointer after `this`. The engine frees each object with its first virtual
// function, the destructor with 0, and then as memory.
typedef int Result;
const Result kFine = 1, kFailed = (Result)0xFFF0BDC0;
inline void* operator new(size_t, void* at) { return at; }

static void* NewVoiceMemory(size_t size) { return EalMemAlloc((unsigned long)size, 8, 0, kVoiceMemory); }

struct NameString {  // G4::GearBasicString<char>
    struct Data {
        long long references;
        uint64 length;
        uint64 more;
        char text[1];
    }* data;
    // The device in the game's settings, for AudioStream; "Default" and nothing are the default one.
    const wchar_t* Read(wchar_t (&to)[128]) const {
        to[0] = 0;
        if (data && data->length)
            MultiByteToWideChar(65001, 0, data->text, -1, to, 128);
        to[127] = 0;
        const wchar_t* def = L"Default";
        int i = 0;
        while (def[i] && to[i] == def[i])
            ++i;
        return def[i] ? to : nullptr;
    }
};

// What the engine has one of for all: the devices register there by their number.
struct AudioCommon {
    virtual void* Destroy(unsigned int) = 0;
    virtual unsigned long PacketSize() = 0;
    virtual unsigned long SampleSize() = 0;
    virtual bool AddCapture(int id, void* capture) = 0;
    virtual bool RemoveCapture(int id, void* capture) = 0;
    virtual bool AddPlayback(int id, void* playback) = 0;
    virtual bool RemovePlayback(int id, void* playback) = 0;
};

// --- the coder: storm::echo::IAudioEncode
class OpusVoiceEncode {
public:
    virtual void* Destroy(unsigned int) {
        m_voice.Stop();
        return this;
    }
    virtual Result* Init(Result* result, void* core, const void* parameters) {
        (void)core, (void)parameters;
        *result = m_voice.Start() ? kFine : kFailed;
        return result;
    }
    virtual Result* Free(Result* result) {
        m_voice.Stop();
        *result = kFine;
        return result;
    }
    virtual bool Encode(void* samples, unsigned int count) {
        m_voice.Add((const short*)samples, (int)count);
        return true;
    }
    virtual unsigned int GetData(unsigned char* to, unsigned int size) {
        return to && size >= (unsigned int)kPieceBytes && m_voice.Take(to) ? kPieceBytes : 0;
    }
    virtual bool HasData() { return m_voice.Waiting() > 0; }
    virtual bool IsEmpty() { return m_voice.Waiting() == 0; }
    virtual unsigned int PeekDataSize() { return m_voice.Waiting() ? kPieceBytes : 0; }
    virtual unsigned int GetPacketSize() const { return kPieceBytes; }

private:
    VoiceEncoder m_voice;
};

// --- the decoder: storm::echo::IAudioDecode
class OpusVoiceDecode {
public:
    virtual void* Destroy(unsigned int) {
        m_voice.Stop();
        return this;
    }
    virtual Result* Init(Result* result, void* core, const void* parameters) {
        (void)core, (void)parameters;
        *result = m_voice.Start() ? kFine : kFailed;
        return result;
    }
    virtual Result* Free(Result* result) {
        m_voice.Stop();
        *result = kFine;
        return result;
    }
    // the running number, then the piece
    virtual bool AddData(const unsigned char* data, unsigned int size) {
        if (data && size == 1 + (unsigned int)kPieceBytes)
            m_voice.Add(data[0], data + 1);
        return false;  // as the original
    }
    virtual unsigned int Decode(void* samples, unsigned int most) {
        return most >= (unsigned int)kVoiceFrame ? (unsigned int)m_voice.Decode((short*)samples) : 0;
    }

private:
    VoiceDecoder m_voice;
};

// --- the microphone: storm::echo::AudioCapture. The engine's own fields are at +8 (its core) and +10, +11 (made, started).

class VoiceMicrophone {
public:
    VoiceMicrophone(AudioCommon* common, int id, const NameString& device) : m_common(common), m_id(id), m_user(this) {
        m_device = device.Read(m_name);
    }
    virtual void* Destroy(unsigned int) {
        m_stream.Stop();
        return this;
    }
    virtual Result* OnInit(Result* result, void* parameters) {
        (void)parameters;
        m_common->AddCapture(m_id, this);
        *result = kFine;
        return result;
    }
    // Only now is the microphone opened, and Windows shows it as in use: with the first player to talk to.
    virtual Result* OnStartup(Result* result) {
        if (!m_stream.Running()) {
            m_gate.Reset();
            m_have = 0;
            m_wasSpeaking = false;
            m_stream.Start(AudioStream::kMicrophone, &m_user, m_device, 1, "voice chat's microphone");
        }
        *result = kFine;
        return result;
    }
    virtual Result* OnUpdate(Result* result) {
        *result = kFine;
        return result;
    }
    virtual Result* OnShutdown(Result* result) {
        m_stream.Stop();
        m_talking = false;
        Lock lock(m_lock);
        m_written = m_read = 0;
        *result = kFine;
        return result;
    }
    virtual Result* OnFree(Result* result) {
        OnShutdown(result);
        m_common->RemoveCapture(m_id, this);
        return result;
    }
    virtual bool HasDevice() { return true; }  // one may be plugged in at any time
    virtual unsigned int GetSamples(void* to, unsigned int most) {
        if (!to)
            return 0;
        Lock lock(m_lock);
        unsigned int n = 0;
        for (; n < most && m_read != m_written; ++n, ++m_read)
            ((short*)to)[n] = m_ring[m_read % kRing];
        return n;
    }
    // 0 to 10, 5 is 1, 10 is 2, as in the original. It is a factor on the samples; Windows' level isn't touched.
    virtual bool SetVolume(unsigned char volume) {
        m_gain = (volume > 10 ? 10 : volume) / 5.0f;
        return true;
    }
    virtual bool IsTalking() { return m_talking; }
    virtual bool HasSamples() {
        Lock lock(m_lock);
        return m_read != m_written;
    }

private:
    struct User : StreamUser {
        explicit User(VoiceMicrophone* o) : owner(o) {}
        VoiceMicrophone* owner;
        void Render(float*, int, int) override {}
        void Capture(const float* samples, int count) override { owner->Capture(samples, count); }
    };
    void Write(const float* frame) {
        for (int i = 0; i < kVoiceFrame; ++i) {
            float v = frame[i] * m_gain * 32767;
            m_ring[m_written++ % kRing] = (short)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        if (m_written - m_read > kRing)
            m_read = m_written - kRing;
    }
    void Capture(const float* samples, int count) {
        for (int i = 0; i < count; ++i) {
            float* frame = m_frames[m_current];
            frame[m_have++] = samples[i];
            if (m_have < kVoiceFrame)
                continue;
            m_have = 0;
            bool speaks = m_gate.Speaks(frame);
            m_talking = speaks;
            if (speaks) {
                Lock lock(m_lock);
                if (!m_wasSpeaking)
                    Write(m_frames[m_current ^ 1]);  // the frame before: words don't begin where they get loud
                Write(frame);
            }
            m_wasSpeaking = speaks;
            m_current ^= 1;
        }
    }

    void* m_core = nullptr;
    unsigned char m_made = 0, m_started = 0;
    enum { kRing = 4 * kVoiceFrame };
    AudioCommon* m_common;
    int m_id;
    wchar_t m_name[128];
    const wchar_t* m_device;
    User m_user;
    AudioStream m_stream;
    VoiceGate m_gate;
    float m_frames[2][kVoiceFrame] = {};
    int m_current = 0, m_have = 0;
    bool m_wasSpeaking = false;
    volatile bool m_talking = false;
    volatile float m_gain = 1;
    SRWLOCK m_lock = {};
    short m_ring[kRing];
    unsigned int m_written = 0, m_read = 0;
};

// --- the speaker: storm::echo::AudioPlayback. Its base class is the engine's: EnablePlayback (182168C30) keeps a tree of the
// players to be heard at +18 and calls Acquire and Release here.
struct AudioDevice {  // storm::echo::AudioDevice
    virtual void* Destroy(unsigned int) = 0;
    virtual void Unused1() = 0;
    virtual void Unused2() = 0;
    virtual unsigned int GetSamples(void* to, unsigned int most) = 0;
};

// One player's voice on its way to the speaker. The engine reads and writes the first fields (PlayableDetails).
class Talker {
public:
    explicit Talker(AudioDevice* d) : device(d) {}
    virtual void* Destroy(unsigned int) { return this; }
    float gain = 1;  // this player's
    AudioDevice* device;
    Talker* next = nullptr;

    void Add(const short* samples, int count) {
        for (int i = 0; i < count; ++i)
            m_ring[m_written++ % kRing] = samples[i] / 32768.0f;
        // The decoder keeps the delay short; this is for a speaker that stood still.
        if (m_written - m_read > kMost)
            m_read = m_written - kStart;
    }
    void Mix(float* to, int frames, int channels, float volume) {
        if (!m_playing && m_written - m_read < kStart)
            return;
        m_playing = true;
        for (int i = 0; i < frames; ++i) {
            if (m_read != m_written)
                m_last = m_ring[m_read++ % kRing];
            else
                m_last *= 0.98f;  // a voice that ends doesn't click
            for (int c = 0; c < channels && c < 2; ++c)
                to[i * channels + c] += m_last * gain * volume;
        }
        if (m_read == m_written)
            m_playing = false;
    }

private:
    enum { kRing = 8 * kVoiceFrame, kStart = kVoiceFrame + kSoundBlock, kMost = 5 * kVoiceFrame };
    float m_ring[kRing];
    unsigned int m_written = 0, m_read = 0;
    float m_last = 0;
    bool m_playing = false;
};

extern "C" {
__declspec(dllimport) void* RBTreeBaseMake(void* self) __asm__("??0RBTreeBase@G4@@QEAA@XZ");
__declspec(dllimport) void RBTreeBaseInit(void* self) __asm__("?Init@RBTreeBase@G4@@IEAAXXZ");
__declspec(dllimport) void* AudioPlaybackDestroy(void* self, unsigned int flags) __asm__("??_EAudioPlayback@echo@storm@@UEAAPEAXI@Z");
__declspec(dllimport) void FreeVoiceMemory(void* p) __asm__("?DoFree@CMemMngPrivate@@YAXPEAX@Z");
}

class VoiceSpeaker {
public:
    VoiceSpeaker(AudioCommon* common, int id, const NameString& device) : m_common(common), m_id(id), m_user(this) {
        m_device = device.Read(m_name);
        RBTreeBaseMake(m_tree);
        *(int*)(m_tree + 0x28) = -1;
        *(void**)(m_tree + 0x30) = nullptr;
        RBTreeBaseInit(m_tree);
    }
    virtual void* Destroy(unsigned int) {
        m_stream.Stop();
        return AudioPlaybackDestroy(this, 0);  // the tree is the base's
    }
    virtual bool IsHeadsetPresent() { return true; }
    virtual Result* OnInit(Result* result, void* parameters) {
        (void)parameters;
        SetVolume(5);
        m_common->AddPlayback(m_id, this);
        *result = kFine;
        return result;
    }
    virtual Result* OnStartup(Result* result) {
        *result = kFine;
        return result;
    }
    // The engine calls this once every 20 ms, after the decoders.
    virtual Result* OnUpdate(Result* result) {
        static short samples[1600];  // the engine has one thread
        for (Talker* t = m_talkers; t; t = t->next)
            if (unsigned int n = t->device->GetSamples(samples, 1600)) {
                Lock lock(m_lock);
                t->Add(samples, (int)n);
            }
        *result = kFine;
        return result;
    }
    virtual Result* OnShutdown(Result* result) {
        *result = kFine;
        return result;
    }
    virtual Result* OnFree(Result* result) {
        m_stream.Stop();
        m_common->RemovePlayback(m_id, this);
        *result = kFine;
        return result;
    }
    virtual Result* Unused(Result* result) {
        *result = kFine;
        return result;
    }
    virtual void* Acquire(AudioDevice* device) {
        void* memory = NewVoiceMemory(sizeof(Talker));
        if (!memory)
            return nullptr;
        Talker* talker = new (memory) Talker(device);
        {
            Lock lock(m_lock);
            talker->next = m_talkers;
            m_talkers = talker;
        }
        if (!m_stream.Running())
            m_stream.Start(AudioStream::kSpeaker, &m_user, m_device, 2, "voice chat's speaker");
        return talker;
    }
    virtual void Release(Talker* talker) {
        bool last;
        {
            Lock lock(m_lock);
            for (Talker** t = &m_talkers; *t; t = &(*t)->next)
                if (*t == talker) {
                    *t = talker->next;
                    break;
                }
            last = !m_talkers;
        }
        if (last)
            m_stream.Stop();
        FreeVoiceMemory(talker);
    }
    // 0 to 80, 5 is 1, as in the original
    virtual void SetVolume(unsigned char volume) {
        float v = volume > 80 ? 80 : volume;
        m_volume = v <= 5 ? v / 5 : 1 + 79 * (v - 5) / 75;
    }

private:
    struct User : StreamUser {
        explicit User(VoiceSpeaker* o) : owner(o) {}
        VoiceSpeaker* owner;
        void Render(float* to, int frames, int channels) override {
            memset(to, 0, sizeof(float) * frames * channels);
            Lock lock(owner->m_lock);
            for (Talker* t = owner->m_talkers; t; t = t->next)
                t->Mix(to, frames, channels, owner->m_volume);
            for (int i = 0; i < frames * channels; ++i)
                to[i] = to[i] > 1 ? 1 : to[i] < -1 ? -1 : to[i];
        }
        void Capture(const float*, int) override {}
    };
    void* m_core = nullptr;
    unsigned char m_made = 0, m_started = 0;
    alignas(8) unsigned char m_tree[0x40];  // +18
    AudioCommon* m_common;
    int m_id;
    wchar_t m_name[128];
    const wchar_t* m_device;
    User m_user;
    AudioStream m_stream;
    Talker* m_talkers = nullptr;
    volatile float m_volume = 1;
    SRWLOCK m_lock = {};
};

// --- P0130: storm::echo::VoiceEngineFactory
void* AllocateAudioEncoder(void* self, const NameString& kind)
    __asm__("?AllocateAudioEncoder@VoiceEngineFactory@echo@storm@@MEAAPEAVIAudioEncode@23@AEBV?$GearBasicString@D@G4@@@Z");
void* AllocateAudioEncoder(void* self, const NameString& kind) {
    (void)self, (void)kind;
    void* memory = NewVoiceMemory(sizeof(OpusVoiceEncode));
    return memory ? new (memory) OpusVoiceEncode : nullptr;
}
void* AllocateAudioDecoder(void* self, const NameString& kind)
    __asm__("?AllocateAudioDecoder@VoiceEngineFactory@echo@storm@@MEAAPEAVIAudioDecode@23@AEBV?$GearBasicString@D@G4@@@Z");
void* AllocateAudioDecoder(void* self, const NameString& kind) {
    (void)self, (void)kind;
    void* memory = NewVoiceMemory(sizeof(OpusVoiceDecode));
    return memory ? new (memory) OpusVoiceDecode : nullptr;
}
void* AllocateAudioCapture(char* self, const void* chatter, unsigned char id, const NameString& device) __asm__(
    "?AllocateAudioCapture@VoiceEngineFactory@echo@storm@@MEAAPEAVAudioCapture@23@AEBVChatterRefId@23@EAEAV?$GearBasicString@D@G4@@@Z");
void* AllocateAudioCapture(char* self, const void* chatter, unsigned char id, const NameString& device) {
    (void)chatter;
    void* memory = NewVoiceMemory(sizeof(VoiceMicrophone));
    return memory ? new (memory) VoiceMicrophone((AudioCommon*)(self + 0x58), id, device) : nullptr;
}
void* AllocateAudioPlayback(char* self, const void* chatter, unsigned char id, const NameString& device) __asm__(
    "?AllocateAudioPlayback@VoiceEngineFactory@echo@storm@@MEAAPEAVAudioPlayback@23@AEBVChatterRefId@23@EAEAV?$GearBasicString@D@G4@@@Z");
void* AllocateAudioPlayback(char* self, const void* chatter, unsigned char id, const NameString& device) {
    (void)chatter;
    void* memory = NewVoiceMemory(sizeof(VoiceSpeaker));
    return memory ? new (memory) VoiceSpeaker((AudioCommon*)(self + 0x58), id, device) : nullptr;
}
