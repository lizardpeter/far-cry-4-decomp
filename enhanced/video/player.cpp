#include "video/player.h"

extern "C" {
__declspec(dllimport) void* CreateThread(void*, uint64, unsigned long (*)(void*), void*, unsigned long, unsigned long*);
__declspec(dllimport) void* CreateEventA(void*, int manual, int set, const char*);
__declspec(dllimport) int SetEvent(void*);
__declspec(dllimport) unsigned long WaitForSingleObject(void*, unsigned long);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) int QueryPerformanceCounter(long long*);
__declspec(dllimport) int QueryPerformanceFrequency(long long*);
__declspec(dllimport) double sin(double);
__declspec(dllimport) double cos(double);
}
static const double kPi = 3.14159265358979323846;
static const double kLatency = 0.03;  // from Render to the ear: the device's two periods and Windows' own

double VideoPlayer::Now() {
    long long count, frequency;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&frequency);
    return (double)count / (double)frequency;
}

bool VideoPlayer::Start(VideoSource* source, const unsigned int* trackIds, int count) {
    unsigned char head[BinkFile::kHead];
    m_source = source;
    if (!source->Read(0, head, sizeof(head)) || !m_file.ReadHead(head))
        return false;
    // No game file has transparency in Bink 2, so there was nothing to learn it from.
    m_second = m_file.version == BinkFile::kBink2;
    if (m_second ? (m_file.flags & BinkFile::kAlpha) != 0 : m_file.version != BinkFile::kBink1)
        return false;
    if (!(m_table = (unsigned char*)VideoAlloc(m_file.TableSize())) || !source->Read(sizeof(head), m_table, m_file.TableSize())
        || !m_file.ReadTable(m_table)
        || !(m_second ? m_video2.Start(m_file.width, m_file.height)
                      : m_video1.Start(m_file.width, m_file.height, (m_file.flags & BinkFile::kAlpha) != 0)))
        return false;

    // a second and a half ahead, in at most 32 MB
    uint64 slots = 3ull * m_file.rateTop / (2ull * m_file.rateBottom);
    if (slots > (32u << 20) / (m_file.largest + 1))
        slots = (32u << 20) / (m_file.largest + 1);
    m_slots = slots < 4 ? 4 : slots > kSlots ? (unsigned int)kSlots : (unsigned int)slots;
    const uint64 room = (m_file.largest + 31ull) & ~15ull;  // the decoder may read 8 bytes past the end
    unsigned char* memory = (unsigned char*)VideoAlloc(room * m_slots);
    if (!memory)
        return false;
    for (unsigned int i = 0; i < m_slots; ++i)
        m_slot[i].packet = memory + i * room;

    m_ringFrames = 4 * kMostRate;
    for (unsigned int i = 0; i < m_file.tracks; ++i)
        for (int k = 0; k < count; ++k)
            if (trackIds[k] == m_file.track[i].id && m_tracks < 4 && m_file.track[i].rate <= kMostRate) {
                Track* t = (Track*)VideoAlloc(sizeof(Track));
                if (!t)
                    return false;
                m_track[m_tracks] = t;
                t->id = trackIds[k];
                t->index = i;
                t->volume = t->shown = 1;
                if (!t->codec.Start(m_file.track[i].rate, m_file.track[i].flags)
                    || !(t->ring = (float*)VideoAlloc(sizeof(float) * m_ringFrames * t->codec.Channels()))) {
                    VideoFree(t);
                    m_track[m_tracks] = nullptr;
                    continue;
                }
                ++m_tracks;
                break;
            }
    if (m_tracks)  // a windowed sinc for each 256th between two samples
        for (int p = 0; p <= 256; ++p)
            for (int i = 0; i < kTaps; ++i) {
                double x = i - (kTaps / 2 - 1) - p / 256.0, w = kPi * x;
                double window = 0.42 + 0.5 * cos(2 * kPi * x / kTaps) + 0.08 * cos(4 * kPi * x / kTaps);
                m_window[p][i] = (float)(x == 0 ? 1 : sin(w) / w * (window > 0 ? window : 0));
            }

    m_ahead = true;
    m_madeAtZero = 0;
    Restart();
    m_wake = CreateEventA(nullptr, 0, 0, nullptr);
    m_ready = CreateEventA(nullptr, 0, 0, nullptr);
    m_thread = CreateThread(nullptr, 0, ThreadMain, this, 0, nullptr);
    if (!m_thread)
        return false;
    if (m_tracks)
        m_stream.Start(AudioStream::kSpeaker, this, nullptr, 2, "a video's sound");
    return true;
}

// Also after a Start that failed half-way: whatever isn't there is null.
void VideoPlayer::Stop() {
    if (m_stream.Running())
        m_stream.Stop();
    if (m_thread) {
        {
            Lock lock(m_lock);
            m_quit = true;
        }
        SetEvent(m_wake);
        WaitForSingleObject(m_thread, 0xFFFFFFFF);
        CloseHandle(m_thread);
    }
    if (m_wake)
        CloseHandle(m_wake);
    if (m_ready)
        CloseHandle(m_ready);
    m_video1.Stop();
    m_video2.Stop();
    for (Track* t : m_track)
        if (t) {
            VideoFree(t->ring);
            VideoFree(t);
        }
    VideoFree(m_slot[0].packet);
    VideoFree(m_table);
    if (m_source)
        m_source->Close();
}

// Everything begins again at position 0. The lock is held, or there is no thread yet.
void VideoPlayer::Restart() {
    m_at = m_read = m_decoded = m_target = 0;
    m_madeAtZero = m_made;
    m_running = m_failed = m_due = false;
    m_heard = 0;
    for (int i = 0; i < m_tracks; ++i) {
        m_track[i]->made = m_track[i]->played = 0;
        m_track[i]->part = 0;
        m_track[i]->silence = 0;
    }
    ++m_epoch;
}

uint64 VideoPlayer::Limit() const {
    uint64 next = m_at + 1;
    return FileFrame(next) == 0 && !m_loops ? m_at : next;
}

unsigned long VideoPlayer::ThreadMain(void* self) {
    ((VideoPlayer*)self)->Work();
    return 0;
}

void VideoPlayer::Work() {
    for (;;) {
        bool decode, read;
        {
            Lock lock(m_lock);
            if (m_quit)
                return;
            uint64 limit = m_target > Limit() ? m_target : Limit();
            decode = !m_failed && m_decoded <= limit && m_decoded < m_read;
            // Told not to read ahead, it still reads what is needed next.
            read = !m_failed && m_read < m_decoded + m_slots && (m_ahead || m_read <= limit)
                   && (m_loops || !m_read || FileFrame(m_read) != 0 || m_read <= limit);
        }
        if (!(decode ? DecodeOne() : read ? ReadOne() : (WaitForSingleObject(m_wake, 0xFFFFFFFF), true)))
            SetEvent(m_ready);
    }
}

bool VideoPlayer::ReadOne() {
    unsigned int epoch, frame;
    uint64 at;
    {
        Lock lock(m_lock);
        epoch = m_epoch;
        at = m_read;
        frame = FileFrame(at);
    }
    Slot& slot = m_slot[at % m_slots];
    slot.size = m_file.FrameSize(frame);
    bool good = m_source->Read(m_file.FrameStart(frame), slot.packet, slot.size);
    Lock lock(m_lock);
    if (epoch != m_epoch)
        return true;
    m_failed = !good;
    m_read += good;
    return good;
}

bool VideoPlayer::DecodeOne() {
    unsigned int epoch, frame;
    uint64 at;
    {
        Lock lock(m_lock);
        epoch = m_epoch;
        at = m_decoded;
        frame = FileFrame(at);
    }
    const Slot& slot = m_slot[at % m_slots];
    const unsigned char *sound[BinkFile::kMostTracks], *picture = nullptr;
    unsigned int soundSize[BinkFile::kMostTracks] = {}, pictureSize = 0;
    m_fillingEpoch = epoch;
    if (m_file.Split(slot.packet, m_file.FrameSize(frame), sound, soundSize, picture, pictureSize)) {
        for (int i = 0; i < m_tracks; ++i) {
            m_filling = m_track[i];
            if (!at)
                m_filling->codec.Reset();
            uint64 before = m_filling->made;
            m_filling->codec.Decode(sound[m_filling->index], soundSize[m_filling->index], Sound, this);
            if (!at && !frame)  // the first packet holds what the later ones are ahead by
                m_filling->lead = (double)(m_filling->made - before) / m_filling->codec.Rate() - (double)m_file.rateBottom / m_file.rateTop;
        }
        if (m_second)  // a damaged one is shown as far as it goes
            m_video2.Decode(picture, pictureSize, m_file.IsKey(frame));
        else
            m_video1.Decode(picture, pictureSize);
    } else
        m_second ? m_video2.Repeat() : m_video1.Repeat();
    Lock lock(m_lock);
    ++m_made;
    if (epoch != m_epoch) {
        m_madeAtZero = m_made;
        return true;
    }
    if (++m_decoded > m_at)
        SetEvent(m_ready);
    return true;
}

// On the worker, for each block of sound.
void VideoPlayer::Sound(void* user, const float* samples, int frames) {
    VideoPlayer& p = *(VideoPlayer*)user;
    Track& t = *p.m_filling;
    const int channels = t.codec.Channels();
    const uint64 room = p.m_ringFrames - kTaps;
    Lock lock(p.m_lock);
    if (p.m_fillingEpoch != p.m_epoch)
        return;
    for (int i = 0; i < frames && (!p.m_running || t.made - t.played < room); ++i, ++t.made)
        for (int c = 0; c < channels; ++c)
            t.ring[t.made % p.m_ringFrames * channels + c] = samples[i * channels + c];
    if (t.made - t.played > room)  // on the way to a frame that was gone to
        t.played = t.made - room;
}

float VideoPlayer::Resample(const Track& t, int channel) const {
    const int channels = t.codec.Channels();
    channel = channel < channels ? channel : 0;
    const float* window = m_window[(int)(t.part * 256 + 0.5)];
    float v = 0;
    for (int i = 0; i < kTaps; ++i) {
        long long at = (long long)t.played + i - (kTaps / 2 - 1);
        if (at >= 0 && at < (long long)t.made)
            v += window[i] * t.ring[(uint64)at % m_ringFrames * channels + channel];
    }
    return v;
}

// On the sound's own thread.
void VideoPlayer::Render(float* samples, int frames, int channels) {
    memset(samples, 0, sizeof(float) * frames * channels);
    Lock lock(m_lock);
    if (!m_running || m_paused)
        return;
    bool goes = false;
    for (int k = 0; k < m_tracks; ++k) {
        Track& t = *m_track[k];
        const double step = (double)t.codec.Rate() / kSoundRate;
        for (int i = 0; i < frames && t.played < t.made; ++i) {
            goes = true;
            if (t.silence) {
                --t.silence;
                continue;
            }
            t.shown += (t.volume - t.shown) * 0.005f;
            for (int c = 0; c < channels && c < 2; ++c)
                samples[i * channels + c] += t.shown * (step == 1 ? t.ring[t.played % m_ringFrames * t.codec.Channels()
                                                                           + (c < t.codec.Channels() ? c : 0)]
                                                                  : Resample(t, c));
            t.part += step;
            if (t.part >= 1) {  // the step is at most 1
                t.part -= 1;
                ++t.played;
            }
        }
    }
    if (!goes)
        return;
    // The device's clock and the computer's aren't the same, and sound can come late: the picture goes by what is heard.
    // Here and not in Due, which the game calls as often as it draws.
    m_heard += frames;
    const double off = Now() - m_start - ((double)m_heard / kSoundRate - kLatency);
    m_start += off > 0.2 || off < -0.2 ? off : off * 0.02;
}

double VideoPlayer::Due() {
    Lock lock(m_lock);
    if (!m_running)
        return 0;
    const double now = m_paused ? m_pausedAt : Now();
    const double due = m_start + (double)(m_at - m_target) * m_file.rateBottom / m_file.rateTop - now;
    m_due = m_due || due <= 0;  // and stays so, though the sound may set the clock back a little
    return m_due && due > 0 ? 0 : due;
}

bool VideoPlayer::Show(void (*copy)(void*, int, const VideoPlane&), void* user) {
    for (;;) {
        {
            Lock lock(m_lock);
            if (m_decoded > m_at)
                break;
            if (m_failed)
                return false;
        }
        SetEvent(m_wake);
        WaitForSingleObject(m_ready, 0xFFFFFFFF);
    }
    // The worker makes at most the one after this, in the other buffer.
    const unsigned int made = m_madeAtZero + (unsigned int)m_at + 1;
    for (int i = 0; i < (m_file.flags & BinkFile::kAlpha ? 4 : 3); ++i)
        copy(user, i, m_second ? m_video2.PlaneOf(made, i) : m_video1.PlaneOf(made, i));
    Lock lock(m_lock);
    if (!m_running) {
        m_running = true;
        m_start = Now();
        for (int i = 0; i < m_tracks; ++i) {  // where in its sound this frame is
            Track& t = *m_track[i];
            double at = (double)m_target * m_file.rateBottom / m_file.rateTop - (m_from ? t.lead : 0);
            if (at < 0)
                t.silence = (uint64)(-at * kSoundRate);
            else if (t.played < (uint64)(at * t.codec.Rate()))
                t.played = (uint64)(at * t.codec.Rate()) < t.made ? (uint64)(at * t.codec.Rate()) : t.made;
        }
        if (m_paused)
            m_pausedAt = m_start;
    }
    return true;
}

void VideoPlayer::Next() {
    {
        Lock lock(m_lock);
        ++m_at;
        m_due = false;
    }
    SetEvent(m_wake);
}

void VideoPlayer::Go(unsigned int frame) {
    unsigned int key = frame;
    while (key && !m_file.IsKey(key))
        --key;
    {
        Lock lock(m_lock);
        Restart();
        m_from = key;
        m_at = m_target = frame - key;
    }
    SetEvent(m_wake);
}

void VideoPlayer::Pause(bool paused) {
    Lock lock(m_lock);
    if (paused == m_paused)
        return;
    m_paused = paused;
    if (paused)
        m_pausedAt = Now();
    else
        m_start += Now() - m_pausedAt;
}

void VideoPlayer::ReadAhead(bool on) {
    {
        Lock lock(m_lock);
        m_ahead = on;
    }
    SetEvent(m_wake);
}

void VideoPlayer::SetVolume(unsigned int trackId, float volume) {
    Lock lock(m_lock);
    for (int i = 0; i < m_tracks; ++i)
        if (m_track[i]->id == trackId)
            m_track[i]->volume = volume;
}

float VideoPlayer::Filled() {
    Lock lock(m_lock);
    uint64 want = m_slots, have = m_read - m_decoded;
    if (!m_loops) {  // up to the end there is only so much
        const uint64 left = m_decoded && !FileFrame(m_decoded) ? 0 : m_file.frames - FileFrame(m_decoded);
        want = left < want ? left : want;
    }
    return have >= want ? 1.f : (float)have / (float)want;
}
