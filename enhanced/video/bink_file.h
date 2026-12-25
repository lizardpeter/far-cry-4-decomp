// What is where in a Bink file. Knows nothing of Windows or of the game.
#pragma once

struct BinkFile {
    enum { kHead = 44, kMostTracks = 32, kAlpha = 0x100000 };
    struct Track {
        unsigned int id, rate, flags;
    };

    unsigned int version;  // the four characters that begin it: KB2g...
    unsigned long long size;
    unsigned int frames, largest, width, height, rateTop, rateBottom, flags, tracks;
    Track track[kMostTracks];

    static const unsigned int kBink1 = 'B' | 'I' << 8 | 'K' << 16 | (unsigned)'i' << 24;
    static const unsigned int kBink2 = 'K' | 'B' << 8 | '2' << 16 | (unsigned)'g' << 24;

    /// From the first kHead bytes. False if it isn't a Bink file that makes sense.
    bool ReadHead(const unsigned char* head);
    /// Bytes from the head to the first frame.
    unsigned int TableSize() const { return tracks * 12 + (m_indexed + 1) * 4; }
    /// From the TableSize() bytes behind the head. They have to stay: they hold where the frames are.
    bool ReadTable(const unsigned char* table);

    unsigned long long FrameStart(unsigned int frame) const { return Entry(frame) & ~1u; }
    unsigned int FrameSize(unsigned int frame) const { return (Entry(frame + 1) & ~1u) - (Entry(frame) & ~1u); }
    bool IsKey(unsigned int frame) const { return Entry(frame) & 1; }

    /// A frame's packet begins with one for each track, and the picture's is what follows. False if they don't fit.
    bool Split(const unsigned char* packet, unsigned int size, const unsigned char* (&sound)[kMostTracks], unsigned int (&soundSize)[kMostTracks],
               const unsigned char*& picture, unsigned int& pictureSize) const;

private:
    static unsigned int Word(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
    unsigned int Entry(unsigned int frame) const { return Word(m_index + frame * 4); }
    const unsigned char* m_index;
    unsigned int m_indexed;
};
