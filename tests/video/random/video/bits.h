// Takes the place of enhanced/video/bits.h in make.cpp: a stream that makes itself up as it is read. What the decoder has read
// is then a valid stream, with every kind of block in it.
#pragma once
#include <random>
#include <vector>

class Bits {
public:
    explicit Bits(unsigned int seed) : m_random(seed) {}
    Bits(const unsigned char*, unsigned int) {}  // for what make.cpp has no use of
    unsigned int Peek(unsigned int count) {
        while (m_have < count) {
            m_ahead |= (unsigned long long)(m_random() & 0xFFFF) << m_have;
            m_have += 16;
        }
        return (unsigned int)(m_ahead & ((1ull << count) - 1));
    }
    void Skip(unsigned int count) {
        Peek(count);
        for (unsigned int i = 0; i < count; ++i, m_ahead >>= 1, --m_have)
            m_taken.push_back(m_ahead & 1);
    }
    unsigned int Read(unsigned int count) {
        unsigned int v = Peek(count);
        Skip(count);
        return v;
    }
    int Signed(int value) { return value && Read(1) ? -value : value; }
    unsigned int Position() const { return (unsigned int)m_taken.size(); }
    void Seek(unsigned int) {}
    void AlignWord() {
        while (m_taken.size() % 32)
            m_taken.push_back(0);
    }
    bool WordsUsed(unsigned int) const { return false; }
    std::vector<unsigned char> Bytes() {
        AlignWord();
        std::vector<unsigned char> bytes(m_taken.size() / 8);
        for (size_t i = 0; i < m_taken.size(); ++i)
            bytes[i / 8] |= (unsigned char)(m_taken[i] << (i % 8));
        return bytes;
    }

private:
    std::mt19937 m_random;
    std::vector<unsigned char> m_taken;
    unsigned long long m_ahead = 0;
    unsigned int m_have = 0;
};
