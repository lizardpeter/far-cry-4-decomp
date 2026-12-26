// Bink 1's pictures, from the reconstruction of Black Ops 2's binkw64.dll (black-ops-2-decomp, reconstructed_dlls/bink).
//
// A picture is one plane after another, each in blocks of 8x8 from the top left. What a block is made of (its kind, colours,
// movement, first coefficients...) comes in nine separate lists. Each list is refilled at the start of a row, when it has run
// dry, with as many values as the stream says.
#include "video/bink1_video.h"
#include "video/bink1_tables.h"
#include "video/bits.h"
#include "video/inverse8.h"

#ifndef VIDEO_DAMAGED
#define VIDEO_DAMAGED() ((void)0)  // tests/video/make.cpp wants to know of everything that a good file doesn't have
#endif

typedef unsigned char byte;
typedef unsigned int uint;

static void Copy(byte* to, const byte* from, int n) {
    for (int i = 0; i < n; ++i)
        to[i] = from[i];
}
static void Fill(byte* to, int value, uint n) {
    for (uint i = 0; i < n; ++i)
        to[i] = (byte)value;
}
static uint Word(const byte* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint)p[3] << 24; }

// One of the 16 Huffman codes, and which value each of its 16 symbols stands for.
struct Code {
    const byte* table;
    uint width;
    byte symbols[16];

    void Read(Bits& bits) {
        uint kind = bits.Read(4);
        table = kCodes + kCodeStart[kind];
        width = kCodeBits[kind];
        for (int i = 0; i < 16; ++i)
            symbols[i] = (byte)i;
        if (!kind)
            return;
        if (bits.Read(1)) {  // the first few, then the rest in order
            uint count = bits.Read(3) + 1, used = 0, at = 0;
            for (; at < count; ++at) {
                symbols[at] = (byte)bits.Read(4);
                used |= 1u << symbols[at];
            }
            for (uint v = 0; v < 16 && at < 16; ++v)
                if (!(used >> v & 1))
                    symbols[at++] = (byte)v;
            return;
        }
        // sorted lists of 1, 2, 4 and 8, merged up to the depth given
        uint depth = bits.Read(2);
        for (uint step = 1, level = 0; level <= depth; step *= 2, ++level) {
            byte merged[16];
            for (uint from = 0; from < 16; from += 2 * step) {
                const byte *a = symbols + from, *b = a + step, *aEnd = b, *bEnd = b + step;
                byte* to = merged + from;
                while (a < aEnd && b < bEnd)
                    *to++ = bits.Read(1) ? *b++ : *a++;
                while (a < aEnd)
                    *to++ = *a++;
                while (b < bEnd)
                    *to++ = *b++;
            }
            Copy(symbols, merged, 16);
        }
    }
    int Get(Bits& bits) const {
        uint entry = table[bits.Peek(width)];
        bits.Skip(entry >> 4);
        return symbols[entry & 15];
    }
    // The library gives up if a code could begin in a word past the end.
    bool Ended(const Bits& bits, uint end) const { return -bits.Position() % 32 < width && bits.WordsUsed(end); }
};

struct Bink1Video::Bundle {
    enum { kSlack = 256 };  // a block may take a few values more than there are
    Code code;
    byte *buffer, *at, *end;
    uint capacity, countBits;

    void Start(byte*& work, uint most, uint more) {
        capacity = most + 512;
        countBits = 0;
        for (uint n = more + 511; n; n >>= 1)
            ++countBits;
        buffer = at = end = work;
        work += (capacity + kSlack + 15) & ~15u;
    }
    // Begins a refill if the list is empty. 0: nothing to read.
    uint Count(Bits& bits, uint size) {
        if (at != end)
            return 0;
        uint count = bits.Read(countBits);
        if (!count || count > capacity / size) {
            Stop();
            return 0;
        }
        at = buffer;
        end = buffer + count * size;
        return count;
    }
    // From here on the list is taken for full and never read again.
    void Stop() {
        VIDEO_DAMAGED();
        at = buffer + 4;
        end = buffer;
    }
    byte* Take(int n) {
        if (at >= end) {
            VIDEO_DAMAGED();
            at = buffer + 4;
        }
        byte* from = at;
        at += n;
        return from;
    }
};

static const byte kZigzag[64] = {0,  1,  4,  5,  8,  9,  12, 13, 2,  3,  6,  7,  10, 11, 14, 15, 24, 25, 44, 45, 16, 17,
                                 20, 21, 26, 27, 46, 47, 18, 19, 22, 23, 28, 29, 32, 33, 48, 49, 52, 53, 30, 31, 34, 35,
                                 50, 51, 54, 55, 36, 37, 40, 41, 56, 57, 60, 61, 38, 39, 42, 43, 58, 59, 62, 63};

// The list of what is still to be looked at while coefficients come bit plane by bit plane: groups of 4, of 16, or single ones.
struct TokenList {
    enum Kind { kGroup, kSplit, kLastGroup, kSingle };
    byte tokens[256];
    uint begin = 128, end = 128;
    void Add(int index, Kind kind) { tokens[end++] = (byte)(index << 2 | kind); }
    void AddFront(int index) { tokens[--begin] = (byte)(index << 2 | kSingle); }
};

// Goes through the list for one bit plane. `one(index)` reads a new value; it returns false to stop everything.
template <class One>
static bool BitPlane(Bits& bits, TokenList& list, One one) {
    auto four = [&](uint index) {
        for (uint i = index; i < index + 4; ++i)
            if (bits.Read(1))
                list.AddFront(i);
            else if (!one(i))
                return false;
        return true;
    };
    for (uint at = list.begin; at < list.end;) {
        byte& token = list.tokens[at];
        uint index = token >> 2;
        if (!token || !bits.Read(1)) {
            ++at;
            continue;
        }
        switch (token & 3) {
        case TokenList::kGroup:
            token = (byte)((index + 4) << 2 | TokenList::kSplit);
            if (!four(index))
                return false;
            break;
        case TokenList::kSplit:
            token = (byte)(index << 2 | TokenList::kLastGroup);
            for (uint i = 1; i < 4; ++i)
                list.Add(index + 4 * i, TokenList::kLastGroup);
            break;
        case TokenList::kLastGroup:
            token = 0;
            ++at;
            if (!four(index))
                return false;
            break;
        default:
            token = 0;
            ++at;
            if (!one(index))
                return false;
        }
    }
    return true;
}

static void ReadCoefficients(Bits& bits, short first, short* out) {
    short values[64] = {};
    TokenList list;
    list.Add(4, TokenList::kGroup);
    list.Add(24, TokenList::kGroup);
    list.Add(44, TokenList::kGroup);
    list.Add(1, TokenList::kSingle);
    list.Add(2, TokenList::kSingle);
    list.Add(3, TokenList::kSingle);
    for (uint plane = bits.Read(4); plane; --plane)
        BitPlane(bits, list, [&](uint index) {
            uint raw = bits.Read(plane), top = 1u << (plane - 1);
            int value = (int)((raw & (top - 1)) | top);
            values[index] = (short)(raw & top ? -value : value);
            return true;
        });
    for (int i = 1; i < 64; ++i)
        out[i] = values[kZigzag[i]];
    out[0] = first;
}

// What is added to a moved block, pixel by pixel. After `most` changes it is over.
static void ReadResidue(Bits& bits, uint most, byte* out) {
    byte values[64] = {}, known[64];
    uint count = 0, changes = 0;
    TokenList list;
    list.Add(4, TokenList::kGroup);
    list.Add(24, TokenList::kGroup);
    list.Add(44, TokenList::kGroup);
    list.Add(0, TokenList::kLastGroup);
    for (uint plane = bits.Read(3) + 1; plane; --plane) {
        int step = 1 << (plane - 1);
        bool more = true;
        for (uint i = 0; more && i < count; ++i)
            if (bits.Read(1)) {
                byte& v = values[known[i]];
                v = (byte)(v + (v & 0x80 ? -step : step));
                more = changes++ != most;
            }
        if (!more || !BitPlane(bits, list, [&](uint index) {
                if (count < 64)
                    known[count++] = (byte)index;
                values[index] = (byte)(bits.Read(1) ? -step : step);
                return changes++ != most;
            }))
            break;
    }
    for (int i = 0; i < 64; ++i)
        out[i] = values[kZigzag[i]];
}

// One pass of the inverse transform, over 8 values `step` apart. Unsigned, as values of a damaged file may wrap.
static int Times(int a, int b) { return (int)((uint)a * (uint)b) >> 11; }
struct Eight {
    uint v[8];
};
static Eight Transform(int c0, int c1, int c2, int c3, int c4, int c5, int c6, int c7) {
    uint sum04 = (uint)c0 + c4, dif04 = (uint)c0 - c4, sum26 = (uint)c2 + c6;
    uint odd26 = (uint)Times((int)((uint)c2 - c6), 0xB50) - sum26;
    uint e0 = sum04 + sum26, e3 = sum04 - sum26, e1 = dif04 + odd26, e2 = dif04 - odd26;
    uint sum35 = (uint)c3 + c5, dif53 = (uint)c5 - c3, sum17 = (uint)c1 + c7, dif17 = (uint)c1 - c7;
    uint o0 = sum17 + sum35, mid = (uint)Times((int)(dif17 + dif53), 0xEC8);
    uint o1 = (uint)Times((int)dif53, -0x14E8) - o0 + mid;
    uint o2 = (uint)Times((int)(sum17 - sum35), 0xB50) - o1;
    uint o3 = (uint)Times((int)dif17, 0x8A9) - mid + o2;
    return {{e0 + o0, e1 + o1, e2 + o2, e3 - o3, e3 + o3, e2 - o2, e1 - o1, e0 - o0}};
}
static void Inverse(const short* c, const int* quant, byte* out) {
    if (Simd::avx2)
        return BinkInverse::Decode(c, quant, out);
    int rows[64];
    for (int x = 0; x < 8; ++x) {
        const short* p = c + x;
        const int* q = quant + x;
        if (!(p[8] | p[16] | p[24] | p[32] | p[40] | p[48] | p[56])) {
            for (int y = 0; y < 8; ++y)
                rows[y * 8 + x] = Times(p[0], q[0]);
            continue;
        }
        Eight e = Transform(Times(p[0], q[0]), Times(p[8], q[8]), Times(p[16], q[16]), Times(p[24], q[24]), Times(p[32], q[32]),
                            Times(p[40], q[40]), Times(p[48], q[48]), Times(p[56], q[56]));
        for (int y = 0; y < 8; ++y)
            rows[y * 8 + x] = (int)e.v[y];
    }
    for (int y = 0; y < 8; ++y) {
        const int* r = rows + y * 8;
        Eight e = Transform(r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
        for (int x = 0; x < 8; ++x)
            out[y * 8 + x] = (byte)((e.v[x] + 0x7F) >> 8);
    }
}

struct Bink1Video::PlaneDecoder {
    enum Block { kSame, kDouble, kMoved, kRuns, kResidue, kIntra, kOneColor, kInter, kTwoColors, kRaw, kKinds };

    Bits& bits;
    uint end;
    const VideoPlane &to, &from;
    Bundle kinds, doubleKinds, colors, patterns, moveX, moveY, intraFirst, interFirst, runs;
    Code highColors[16];
    int highColor = 0;

    PlaneDecoder(Bits& b, uint limit, const VideoPlane& t, const VideoPlane& f, byte* work) : bits(b), end(limit), to(t), from(f) {
        uint blocks = to.width / 8;
        kinds.Start(work, blocks, blocks);
        doubleKinds.Start(work, blocks / 2, blocks / 2);
        colors.Start(work, blocks * 64, blocks * 64);
        patterns.Start(work, blocks * 8, blocks * 8);
        moveX.Start(work, blocks, blocks);
        moveY.Start(work, blocks, blocks);
        intraFirst.Start(work, blocks * 2 + 512, blocks);
        interFirst.Start(work, blocks * 2 + 512, blocks);
        runs.Start(work, blocks * 48, blocks * 48);
    }
    static uint WorkSize(uint blocks) { return blocks * 128 + 9 * (512 + Bundle::kSlack + 16) + 1024; }

    void ReadKinds(Bundle& b) {
        uint count = b.Count(bits, 1);
        if (!count)
            return;
        if (bits.Read(1))
            return Fill(b.buffer, bits.Read(4), count);
        static const byte kRepeats[4] = {4, 8, 12, 32};
        byte last = 0;
        for (uint i = 0; i < count;) {
            if (b.code.Ended(bits, end))
                return b.Stop();
            int v = b.code.Get(bits);
            if (v < 12) {
                b.buffer[i++] = last = (byte)v;
                continue;
            }
            uint n = kRepeats[v - 12];
            if (n > count - i) {
                VIDEO_DAMAGED();
                break;
            }
            Fill(b.buffer + i, last, n);
            i += n;
        }
    }
    void ReadColors() {
        uint count = colors.Count(bits, 1);
        if (!count)
            return;
        bool one = bits.Read(1) != 0;
        for (uint i = 0; i < (one ? 1 : count); ++i) {
            if (highColors[highColor].Ended(bits, end))
                return colors.Stop();
            highColor = highColors[highColor].Get(bits);
            colors.buffer[i] = (byte)(highColor << 4 | colors.code.Get(bits));
        }
        if (one)
            Fill(colors.buffer, colors.buffer[0], count);
    }
    void ReadPatterns() {
        uint count = patterns.Count(bits, 1);
        for (uint i = 0; i < count; ++i) {
            if (patterns.code.Ended(bits, end))
                return patterns.Stop();
            int low = patterns.code.Get(bits);
            patterns.buffer[i] = (byte)(patterns.code.Get(bits) << 4 | low);
        }
    }
    void ReadMoves(Bundle& b, bool isSigned) {
        uint count = b.Count(bits, 1);
        if (!count)
            return;
        if (bits.Read(1)) {
            int v = bits.Read(4);
            return Fill(b.buffer, isSigned ? bits.Signed(v) : v, count);
        }
        for (uint i = 0; i < count; ++i) {
            if (b.code.Ended(bits, end))
                return b.Stop();
            int v = b.code.Get(bits);
            b.buffer[i] = (byte)(isSigned ? bits.Signed(v) : v);
        }
    }
    void ReadFirsts(Bundle& b, bool isSigned) {
        uint count = b.Count(bits, 2);
        if (!count)
            return;
        int v = isSigned ? bits.Signed(bits.Read(10)) : bits.Read(11);
        short* out = (short*)b.buffer;
        out[0] = (short)v;
        for (uint i = 1; i < count;) {
            uint group = count - i < 8 ? count - i : 8;
            if (-bits.Position() % 32 < 4 && bits.WordsUsed(end))
                return b.Stop();
            uint width = bits.Read(4);
            for (; group; --group) {
                if (width)
                    v += bits.Signed(bits.Read(width));
                out[i++] = (short)v;
            }
        }
    }

    void Put(byte* out, const byte* block, int size) {  // 8 or 16 pixels wide
        using Pixels = byte __attribute__((vector_size(8)));
        for (int y = 0; y < 8; ++y, block += 8) {
            Pixels row;
            __builtin_memcpy(&row, block, 8);
            if (size == 8) {
                __builtin_memcpy(out + y * to.stride, &row, 8);
            } else {
                const auto twice = __builtin_shufflevector(row, row, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7);
                __builtin_memcpy(out + 2 * y * to.stride, &twice, 16);
                __builtin_memcpy(out + (2 * y + 1) * to.stride, &twice, 16);
            }
        }
    }
    bool Runs(byte* block) {
        const byte* run = runs.Take(0);
        const byte* color = colors.Take(0);
        const byte* order = kPatterns + 64 * bits.Read(4);
        int at = 0;
        while (at < 63) {
            int n = *run++ + 1;
            if (n > 64 - at)
                return false;
            if (bits.Read(1)) {
                for (; n; --n)
                    block[order[at++]] = *color;
                ++color;
            } else
                for (; n; --n)
                    block[order[at++]] = *color++;
        }
        if (at == 63)
            block[order[63]] = *color++;
        runs.at = (byte*)run;
        colors.at = (byte*)color;
        return true;
    }
    void Coefficients(Bundle& firsts, const int* quants, byte* block) {
        short c[64];
        short first = *(short*)firsts.Take(2);
        ReadCoefficients(bits, first, c);
        Inverse(c, quants + 64 * bits.Read(4), block);
    }
    // The kinds that a block of 8 and one of double size have in common. False: not one of them.
    bool Whole(int kind, byte* block) {
        switch (kind) {
        case kRuns: return Runs(block);
        case kIntra: Coefficients(intraFirst, kIntraQuant, block); return true;
        case kOneColor: Fill(block, *colors.Take(1), 64); return true;
        case kRaw: Copy(block, colors.Take(64), 64); return true;
        case kTwoColors: {
            const byte *two = colors.Take(2), *mask = patterns.Take(8);
            for (int i = 0; i < 64; ++i)
                block[i] = two[mask[i / 8] >> (i % 8) & 1];
            return true;
        }
        }
        return false;
    }
    const byte* Moved(int x, int y) {
        if (moveY.at >= moveY.end || moveX.at >= moveX.end)
            VIDEO_DAMAGED();
        if (moveY.at >= moveY.end) {
            moveY.at = moveY.buffer + 4;
            moveX.at = moveX.buffer + 4;
        }
        int dx = (signed char)*moveX.at++, dy = (signed char)*moveY.at++;
        long long at = (long long)(y + dy) * from.stride + x + dx;
        long long last = (long long)(from.height - 8) * from.stride + from.width - 8;
        if (at < 0 || at > last) {
            VIDEO_DAMAGED();
            return nullptr;
        }
        return from.pixels + at;
    }

    bool Decode() {
        kinds.code.Read(bits);
        doubleKinds.code.Read(bits);
        for (Code& c : highColors)
            c.Read(bits);
        colors.code.Read(bits);
        patterns.code.Read(bits);
        moveX.code.Read(bits);
        moveY.code.Read(bits);
        runs.code.Read(bits);
        for (int y = 0; y < to.height; y += 8) {
            ReadKinds(kinds);
            ReadKinds(doubleKinds);
            ReadColors();
            ReadPatterns();
            ReadMoves(moveX, true);
            ReadMoves(moveY, true);
            ReadFirsts(intraFirst, false);
            ReadFirsts(interFirst, true);
            ReadMoves(runs, false);
            for (int x = 0; x < to.width; x += 8) {
                if (colors.at > colors.end || runs.at > runs.end)
                    VIDEO_DAMAGED();
                if (bits.WordsUsed(end) || kinds.at >= kinds.end)
                    continue;  // the picture stays what the buffer held; the library's encoder leaves such blocks at the end
                byte* out = to.pixels + y * to.stride + x;
                const byte* same = from.pixels + y * from.stride + x;
                byte block[64];
                int kind = *kinds.at++;
                switch (kind) {
                case kSame:
                    for (int i = 0; i < 8; ++i)
                        Copy(out + i * to.stride, same + i * from.stride, 8);
                    break;
                case kDouble: {
                    if (x + 16 > to.width)
                        break;
                    x += 8;
                    if (y & 8 || doubleKinds.at >= doubleKinds.end)
                        break;  // the lower half: the row above has written it
                    int whole = *doubleKinds.at++;
                    if (y + 16 > to.height || !Whole(whole, block))
                        return false;
                    Put(out, block, 16);
                    break;
                }
                case kMoved:
                case kResidue:
                case kInter: {
                    const byte* moved = Moved(x, y);
                    if (!moved)
                        break;
                    Fill(block, 0, 64);
                    if (kind == kResidue) {
                        uint most = bits.Read(7);
                        ReadResidue(bits, most, block);
                    } else if (kind == kInter)
                        Coefficients(interFirst, kInterQuant, block);
                    for (int row = 0; row < 8; ++row) {
                        using Pixels = byte __attribute__((vector_size(8)));
                        Pixels prediction, residual;
                        __builtin_memcpy(&prediction, moved + row * from.stride, 8);
                        __builtin_memcpy(&residual, block + row * 8, 8);
                        prediction += residual;
                        __builtin_memcpy(out + row * to.stride, &prediction, 8);
                    }
                    break;
                }
                default:
                    if (!Whole(kind, block))
                        return false;
                    Put(out, block, 8);
                }
            }
        }
        return true;
    }
};

bool Bink1Video::Start(int width, int height, bool alpha) {
    m_alpha = alpha;
    uint size = 0;
    for (int pass = 0; pass < 2; ++pass) {
        byte* at = m_memory;
        for (auto& picture : m_planes)
            for (int i = 0; i < (alpha ? 4 : 3); ++i) {
                bool full = i == kPlaneY || i == kPlaneA;
                VideoPlane& p = picture[i];
                p.width = p.stride = ((full ? width : (width + 1) / 2) + 7) & ~7;
                p.height = ((full ? height : (height + 1) / 2) + 7) & ~7;
                p.pixels = at;
                at += pass ? p.stride * p.height : 0;
                size += pass ? 0 : p.stride * p.height;
            }
        if (!pass && !(m_memory = (byte*)VideoAlloc(size)))
            return false;
    }
    m_workSize = PlaneDecoder::WorkSize(m_planes[0][kPlaneY].width / 8);
    m_work = (byte*)VideoAlloc(m_workSize);
    return m_work != nullptr;
}

void Bink1Video::Stop() {
    VideoFree(m_memory);
    VideoFree(m_work);
    m_memory = m_work = nullptr;
}

void Bink1Video::Repeat() {
    const VideoPlane *from = m_planes[m_shown], *to = m_planes[m_shown ^ 1];
    m_shown ^= 1;
    for (int i = 0; i < (m_alpha ? 4 : 3); ++i)
        Copy(to[i].pixels, from[i].pixels, to[i].stride * to[i].height);
}

bool Bink1Video::Decode(const byte* packet, uint size) {
    size &= ~3u;
    if (size < 8) {
        Repeat();
        return false;
    }
    const VideoPlane *from = m_planes[m_shown], *to = m_planes[m_shown ^ 1];
    m_shown ^= 1;
    Bits bits(packet, size);
    auto plane = [&](int i) {
        PlaneDecoder d(bits, size + 4, to[i], from[i], m_work);
        bool good = d.Decode();
        bits.AlignWord();
        return good;
    };
    uint luma = 0;
    if (m_alpha) {
        luma = Word(packet);
        bits.Seek(32);
        if (luma < 4 || luma & 3 || luma > size - 8 || !plane(kPlaneA))
            return false;
    }
    uint colors = Word(packet + luma);
    bits.Seek((luma + 4) * 8);
    if (colors < 4 || colors & 3 || colors > size - luma || !plane(kPlaneY))
        return false;
    bits.Seek((luma + colors) * 8);
    return plane(kPlaneU) && plane(kPlaneV);
}
