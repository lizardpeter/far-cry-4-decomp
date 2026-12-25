// The pictures of Bink 1 (files that begin with BIKi). Knows nothing of Windows or of the game.
#pragma once

struct VideoPlane {
    unsigned char* pixels;
    int width, height, stride;  // width and height in whole blocks of 8
};

/// Planes in the order of the file's own: brightness, then the two of colour, then transparency.
enum { kPlaneY, kPlaneU, kPlaneV, kPlaneA, kPlanes };

class Bink1Video {
public:
    /// False if there is no memory.
    bool Start(int width, int height, bool alpha);
    void Stop();
    /// Makes the next picture from the one before. False if the packet is damaged; the picture is then what came out until there.
    /// `packet` needs 8 readable bytes behind its `size`.
    bool Decode(const unsigned char* packet, unsigned int size);
    /// Makes the next picture the same as the one before.
    void Repeat();
    const VideoPlane& Plane(int plane) const { return m_planes[m_shown][plane]; }
    /// Of the picture that `made` calls of Decode have led to. The last one and the one before exist: Decode doesn't touch the
    /// last while it makes the next.
    const VideoPlane& PlaneOf(unsigned int made, int plane) const { return m_planes[made & 1][plane]; }

private:
    struct Bundle;
    struct PlaneDecoder;
    VideoPlane m_planes[2][kPlanes] = {};
    unsigned char *m_memory = nullptr, *m_work = nullptr;
    unsigned int m_workSize = 0;
    int m_shown = 0;
    bool m_alpha = false;
};

void* VideoAlloc(unsigned long long size);  // zeroed
void VideoFree(void* memory);
