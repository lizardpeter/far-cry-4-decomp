// Sound to and from Windows through WASAPI: one stream to a speaker or from a microphone, on a thread of its own that wakes
// when the device wants something. 48 kHz, float; Windows converts to what the device runs at. Shared mode, so other
// programs go on being heard, and nothing here touches a volume or a setting of Windows.
//
// The stream follows the default device when the player changes it or unplugs it. While there is no device at all, a
// speaker's callback goes on being called at the same pace, so that whoever makes the sound doesn't stop.
#pragma once

const int kSoundRate = 48000;
const int kSoundBlock = 480;  // the most frames in one call: 10 ms

struct StreamUser {
    /// Speaker: fill `frames` frames of `channels` channels (as asked for, or 2).
    virtual void Render(float* samples, int frames, int channels) = 0;
    /// Microphone: one channel.
    virtual void Capture(const float* samples, int frames) = 0;
};

class AudioStream {
public:
    enum Kind { kSpeaker, kMicrophone };
    /// `device` is part of a device's name in Windows, or null for the default one. `channels`: what a speaker gets if the
    /// device has at least 4, front left first in Windows' order; other devices get 2.
    bool Start(Kind kind, StreamUser* user, const wchar_t* device, int channels, const char* name);
    void Stop();
    bool Running() const { return m_thread != nullptr; }

private:
    static unsigned long ThreadMain(void* self);
    void Run();
    bool Open();
    void Close();
    bool Turn();
    bool IsStillDefault();

    Kind m_kind;
    StreamUser* m_user;
    const char* m_name;
    int m_wanted, m_channels;
    wchar_t m_device[128];
    wchar_t m_id[256];
    void *m_thread = nullptr, *m_stop, *m_ready;
    struct IMMDeviceEnumerator* m_devices;
    struct IAudioClient* m_client;
    struct IAudioRenderClient* m_render;
    struct IAudioCaptureClient* m_capture;
    unsigned int m_buffer, m_ahead;  // frames: the device's buffer, and how many to have waiting in it
    bool m_isDefault;
};
