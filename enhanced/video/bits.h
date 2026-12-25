// The bit stream of Bink: from the lowest bit up. Reading past the end gives zeros, whatever a damaged file says.
#pragma once

class Bits {
public:
    /// `data` needs 8 readable bytes behind its `size`.
    Bits(const unsigned char* data, unsigned int size) : m_data(data), m_size(size) {}
    unsigned int Peek(unsigned int count) const {  // up to 32
        unsigned int at = m_pos >> 3;
        if (at >= m_size)
            return 0;
        unsigned long long v = 0;
        for (int i = 7; i >= 0; --i)  // the compiler makes one load of it
            v = v << 8 | m_data[at + i];
        return (unsigned int)(v >> (m_pos & 7)) & (unsigned int)((1ull << count) - 1);
    }
    void Skip(unsigned int count) {
        if (m_pos < 0xF0000000u)  // stays past the end rather than coming round
            m_pos += count;
    }
    unsigned int Read(unsigned int count) {
        unsigned int v = Peek(count);
        Skip(count);
        return v;
    }
    /// Reads a sign bit for a value that isn't 0.
    int Signed(int value) { return value && Read(1) ? -value : value; }
    unsigned int Position() const { return m_pos; }  // in bits
    void Seek(unsigned int bits) { m_pos = bits; }
    void AlignWord() { m_pos = (m_pos + 31) & ~31u; }
    /// The library reads words of 32 bits ahead of need. Whether it has read the one before `end` (in bytes).
    bool WordsUsed(unsigned int end) const { return (m_pos + 31) / 32 >= end / 4; }

private:
    const unsigned char* m_data;
    unsigned int m_size, m_pos = 0;
};
