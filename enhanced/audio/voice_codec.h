// A voice as Opus in the pieces that the game's network sends: 48 kHz, 64 kbit/s, frames of 20 ms. No Windows here, so that
// tests/audio can run it on Linux.
//
// The network carries pieces of 20 bytes, each with the running number of the sender's pieces (8 bits, the first is 1),
// at most 10 in each 20 ms. A frame of 160 bytes is exactly 8 of them, so a piece's number says which frame and which part
// of it it is, and nothing else has to be sent.
#pragma once

struct OpusEncoder;
struct OpusDecoder;

const int kVoiceRate = 48000, kVoiceBits = 64000;
const int kVoiceFrame = 960;         // samples: 20 ms
const int kFrameBytes = 160, kPieceBytes = 20, kPieces = kFrameBytes / kPieceBytes;

class VoiceEncoder {
public:
    bool Start();
    void Stop();
    void Add(const short* samples, int count);
    /// The next piece, false if there is none.
    bool Take(unsigned char* piece);
    int Waiting() const { return (int)(m_made - m_sent) * kPieces - m_piece; }  // pieces

private:
    enum { kQueue = 4 };  // frames; what waits longer is too late to be of use
    OpusEncoder* m_opus = nullptr;
    short m_samples[kVoiceFrame];
    int m_have = 0;
    unsigned char m_frames[kQueue][kFrameBytes];
    unsigned int m_made = 0, m_sent = 0;  // frames, ever
    int m_piece = 0;                      // of the frame `m_sent`
};

class VoiceDecoder {
public:
    bool Start();
    void Stop();
    /// A piece and its number, in whatever order they come.
    void Add(unsigned char number, const unsigned char* piece);
    /// Called every 20 ms: a frame of samples, or 0 while nobody speaks.
    int Decode(short* samples);

    unsigned int decoded = 0, concealed = 0, late = 0;  // for tests

private:
    // The game's network sends when it gets to it, so several frames can come at once and later than the last ones lasted.
    // How long a voice waits before it starts follows from what happens: longer after it ran dry, and shorter again when
    // for seconds there was always more waiting than was needed.
    enum {
        kSlots = 32,
        kLeastWait = 1, kMostWait = 8,  // frames of 20 ms
        kConceal = 5,                   // frames that are made up when nothing comes; then the voice has ended
        kResumed = 15,                  // it hadn't, if it goes on within this many
        kLook = 100,                    // frames over which the least that was waiting is looked at
    };
    struct Slot {
        unsigned int frame;
        unsigned int parts;  // a bit for each piece that is here
        unsigned char bytes[kFrameBytes];
    };
    bool Whole(unsigned int frame) const {
        const Slot& s = m_slots[frame % kSlots];
        return s.frame == frame && s.parts == (1u << kPieces) - 1;
    }
    OpusDecoder* m_opus = nullptr;
    Slot m_slots[kSlots];
    unsigned int m_newest = 0, m_played = 0;  // running numbers of frames
    int m_tooOld = 0, m_missing = 0, m_waited = 0;
    int m_wait = kLeastWait;   // frames, before a voice starts
    int m_ended = 0;           // frames since the last one ended
    int m_least = kSlots, m_looked = 0, m_calm = 0;
    bool m_any = false, m_speaking = false;
};
