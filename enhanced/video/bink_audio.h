// The sound of Bink files, 1 and 2 alike: blocks of coefficients of a cosine transform that overlap by a sixteenth.
// Knows nothing of Windows or of the game.
#pragma once

class BinkAudio {
public:
    enum { kTransformed = 0x1000, kStereo = 0x2000, kMostFrame = 2048, kMostChannels = 2 };

    /// `flags` are the track's in the file. False if it is of the older kind without kTransformed, which this doesn't play.
    bool Start(unsigned int rate, unsigned int flags);
    int Channels() const { return m_channels; }
    unsigned int Rate() const { return m_rate; }
    /// Sample frames that one block makes.
    int BlockFrames() const { return m_size - m_size / 16; }
    /// Forgets the block before, after a jump.
    void Reset() { m_first = true; }
    /// Decodes a packet, and calls `out(user, samples, frames)` for each of its blocks: -1 to 1, the channels alternating.
    /// `packet` needs 8 readable bytes behind its `size`.
    void Decode(const unsigned char* packet, unsigned int size, void (*out)(void* user, const float* samples, int frames), void* user);

private:
    bool Channel(class Bits& bits, float* to);
    void Transform(float* values);

    int m_channels, m_size, m_bands;  // m_size: coefficients in a block
    unsigned int m_rate;
    bool m_first;
    int m_ends[26];
    float m_steps[96];
    unsigned short m_reverse[kMostFrame];
    float m_turn[kMostFrame][2], m_half[kMostFrame][2];  // stage-local rotations and input rotations
    float m_block[kMostChannels][kMostFrame];
    float m_tail[kMostChannels][kMostFrame / 16];
    float m_samples[kMostChannels * kMostFrame];
};
