// Plays a Bink file: a thread of its own reads ahead, has the next picture ready before it is asked for, and keeps the sound
// supplied. The picture's clock follows the sound.
#pragma once
#include "fc4.h"
#include "audio/stream.h"
#include "runtime/lock.h"
#include "video/bink1_video.h"
#include "video/bink2_video.h"
#include "video/bink_audio.h"
#include "video/bink_file.h"

struct VideoSource {
    virtual bool Read(uint64 at, void* to, unsigned int size) = 0;
    virtual void Close() = 0;
};

class VideoPlayer : StreamUser {
public:
    /// Plays the tracks whose numbers in the file (`id`) are listed. Takes over `source`. False if it isn't a file for us.
    bool Start(VideoSource* source, const unsigned int* trackIds, int count);
    void Stop();

    const BinkFile& File() const { return m_file; }
    /// Its width and height are what the game's textures are made for.
    const VideoPlane& Plane(int plane) const { return m_second ? m_video2.PlaneOf(0, plane) : m_video1.PlaneOf(0, plane); }
    /// Frames count from 0.
    unsigned int Frame() const { return FileFrame(m_at); }
    bool HasSound() const { return m_tracks != 0; }
    bool Failed() const { return m_failed; }

    /// Waits until the frame's picture is there, and calls `copy(user, plane number, plane)`. The clock begins with the first.
    bool Show(void (*copy)(void* user, int plane, const VideoPlane& from), void* user);
    void Next();
    void Go(unsigned int frame);
    void Pause(bool paused);
    void WillLoop(bool loops) { m_loops = loops; }
    void ReadAhead(bool on);
    void SetVolume(unsigned int trackId, float volume);

    /// Seconds from now until the frame is due; negative when it is late.
    double Due();
    /// How much of the read-ahead there is, 0 to 1.
    float Filled();

private:
    enum { kSlots = 64, kTaps = 32, kMostRate = 48000 };
    struct Track {
        BinkAudio codec;
        unsigned int id, index;
        float volume, shown;  // shown: what the volume has got to, so that it doesn't click
        float* ring;          // m_ringFrames frames of the track's own rate
        uint64 made, played;  // frames
        double part;          // of the next frame, already played
        double lead;          // seconds: a packet's sound is for this much after its picture
        uint64 silence;       // frames to wait before it begins
    };
    struct Slot {
        unsigned char* packet;
        unsigned int size;
    };

    unsigned int FileFrame(uint64 at) const { return (unsigned int)((m_from + at) % m_file.frames); }
    uint64 Limit() const;  // the last frame that may be prepared
    static unsigned long ThreadMain(void* self);
    void Work();
    bool ReadOne();
    bool DecodeOne();
    static void Sound(void* user, const float* samples, int frames);
    void Render(float* samples, int frames, int channels) override;
    void Capture(const float*, int) override {}
    float Resample(const Track& track, int channel) const;
    double Now();
    void Restart();

    BinkFile m_file;
    VideoSource* m_source;
    unsigned char* m_table;
    Bink1Video m_video1;
    Bink2Video m_video2;
    bool m_second;                        // Bink 2
    Track* m_track[4];
    int m_tracks;
    unsigned int m_ringFrames;
    AudioStream m_stream;
    float m_window[256 + 1][kTaps];

    // Positions count frames from where playing last began, and go on counting when the video loops.
    SRWLOCK m_lock;
    void *m_thread, *m_wake, *m_ready;
    Slot m_slot[kSlots];
    unsigned int m_slots, m_from;         // m_from: the file's frame that is position 0
    uint64 m_at, m_read, m_decoded;       // shown; read up to; decoded up to
    uint64 m_target;                      // after a jump: the frame that is wanted; no sound of those before it
    unsigned int m_made, m_madeAtZero;    // pictures decoded by m_video, and how many when position 0 began
    unsigned int m_epoch;                 // counts jumps
    bool m_quit, m_loops, m_ahead, m_failed, m_paused, m_running;
    Track* m_filling;
    unsigned int m_fillingEpoch;

    double m_start, m_pausedAt;           // seconds; when position 0 was due
    uint64 m_heard;                       // frames of the device's 48 kHz since position 0
    bool m_due;                           // the next frame has been said to be due
};
