// The pictures of Bink 2 (files that begin with KB2g). Knows nothing of Windows or of the game.
#pragma once
#include "video/bink1_video.h"

class Bink2Video {
public:
    /// False if there is no memory.
    bool Start(int width, int height);
    void Stop();
    /// Makes the next picture from the one before. False if the packet can't be decoded.
    /// `packet` needs 8 readable bytes behind its `size`. A `key` picture doesn't need the one before.
    bool Decode(const unsigned char* packet, unsigned int size, bool key);
    void Repeat();
    const VideoPlane& Plane(int plane) const { return m_planes[m_shown][plane]; }
    const VideoPlane& PlaneOf(unsigned int made, int plane) const { return m_planes[made & 1][plane]; }

private:
    struct Decoder;
    VideoPlane m_planes[2][3] = {};
    unsigned char *m_memory = nullptr, *m_work = nullptr;
    int m_shown = 0;
};
