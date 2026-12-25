// Bink 2's pictures, read from Far Cry 4's bink2w64.dll (May 2014). Addresses are its RVAs.
//
// A picture is made of macroblocks of 32x32: four squares of 16x16 of brightness and one of 16x16 for each colour, all in
// blocks of 8x8. Each is one of four kinds: made anew, moved, moved with something added, or the same. The picture is cut in
// two slices that don't look at each other, so that the original can use two processors.
#include "video/bink2_video.h"
#include "video/bink2_tables.h"
#include "video/bits.h"

typedef unsigned char byte;
typedef unsigned int uint;
// Vectors of 16 bytes, for any address. The compiler makes SSE2 of them.
typedef short Eight __attribute__((vector_size(16)));
typedef byte Sixteen __attribute__((vector_size(16)));
struct __attribute__((packed)) AnySixteen {
    Sixteen v;
};
static Sixteen Load(const byte* p) { return ((const AnySixteen*)p)->v; }
static void Store(byte* p, Sixteen v) { ((AnySixteen*)p)->v = v; }
static Eight Low(Sixteen v) {
    const Sixteen no = {};
    return (Eight)__builtin_shufflevector(v, no, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23);
}
static Eight High(Sixteen v) {
    const Sixteen no = {};
    return (Eight)__builtin_shufflevector(v, no, 8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31);
}
static Eight Limit(Eight v) {  // to a pixel's range
    v &= ~(v >> 15);
    Eight over = (Eight)(v > 255);
    return (v & ~over) | (over & 255);
}
static void StoreHalf(byte* p, Eight v) {
    struct __attribute__((packed)) Any {
        long long v;
    };
    v = Limit(v);
    ((Any*)p)->v = ((__attribute__((vector_size(16))) long long)__builtin_shufflevector((Sixteen)v, (Sixteen)v, 0, 2, 4, 6, 8, 10, 12, 14, 0, 2,
                                                                                       4, 6, 8, 10, 12, 14))[0];
}
static Eight LoadHalf(const byte* p) {
    return Eight{p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]};
}
static Sixteen Pack(Eight a, Eight b) {
    return __builtin_shufflevector((Sixteen)Limit(a), (Sixteen)Limit(b), 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30);
}

static uint Word(const byte* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint)p[3] << 24; }
static int Min(int a, int b) { return a < b ? a : b; }
static int Max(int a, int b) { return a > b ? a : b; }
static int Clamp(int v, int low, int high) { return Max(low, Min(v, high)); }
static int Median(int a, int b, int c) { return Max(Min(a, b), Min(Max(a, b), c)); }
static byte Pixel(int v) { return (byte)Clamp(v, 0, 255); }

// What is kept of a block of 8x8 for its neighbours: its mean, how smooth it is, and whether its macroblock was made anew.
enum Info { kMean = 0xFFF, kSmoothStep = 0x2000, kSmooth = 0x6000, kAnew = 0x8000 };
static int Mean(uint info) { return (int)(info << 20) >> 20; }

struct Vector {
    int at[2];
};
struct Macroblock {
    Vector move[4];
    byte strength[2];  // of what is made anew, and of what is added
};

struct Bink2Video::Decoder {
    enum Kind { kIntra, kSame, kMoved, kAdded };
    enum Edge { kTop = 1, kLeft = 2 };  // there is nothing beyond

    Bits bits;
    const VideoPlane *to, *from;
    Macroblock* blocks;       // of the whole picture
    unsigned short* info[3];  // of the whole picture, one for each 8x8
    int columns;
    bool key;
    // the row's
    byte kinds[4];
    uint patterns[2][3];

    Decoder(const byte* data, uint size) : bits(data, size) {}

    // ---- numbers in the stream
    int Kind_() {  // 3A130: the likelier it was, the shorter
        int at = bits.Read(1) ? 0 : bits.Read(1) ? 1 : bits.Read(1) ? 3 : 2;
        byte kind = kinds[at];
        if (at) {
            kinds[at] = kinds[at - 1];
            kinds[at - 1] = kind;
        }
        return kind;
    }
    int Strength(int expected) {  // 2C6D0
        int v = 0;
        while (v < 4 && !bits.Read(1))
            ++v;
        if (v == 3)
            v += bits.Read(1);
        else if (v == 4)
            v = 5 + bits.Read(5);
        return (byte)(expected + bits.Signed(v));
    }
    int Movement() {  // in 2BD50
        int zeros = 0;
        while (zeros < 16 && !bits.Read(1))
            ++zeros;
        int v = (1 << zeros) - 1 + (int)bits.Read(zeros);
        return v & 1 ? -(v >> 1) - 1 : v >> 1;
    }
    int Level() {  // ones, then a zero; from 4 on the ones are the size of a number
        int ones = 0;
        while (ones < 11 && bits.Read(1))
            ++ones;
        if (ones == 11)
            bits.Skip(1);  // what would be the zero
        return ones;
    }
    int Extended(int ones) { return ones < 4 ? ones : (int)bits.Read(ones - 3) + 2 + (1 << (ones - 3)); }

    // Which of the 8x8 have coefficients. The upper half says that all use the second code for skips.
    uint LumaPattern(uint before) {  // 2C3C0
        uint ones = 0, flip = 0, pattern = 0;
        for (int i = 0; i < 16; ++i)
            ones += before >> i & 1;
        if (ones > 7) {
            flip = 0xFFFF;
            ones = 16 - ones;
        }
        if (!bits.Read(1)) {
            if (ones > 3)
                pattern = bits.Read(16);
            else
                for (int i = 0; i < 16; i += 4)
                    if (!bits.Read(1))
                        pattern |= bits.Read(4) << i;
        }
        pattern ^= flip;
        return bits.Read(1) ? pattern << 16 | pattern : pattern;
    }
    uint ColorPattern(uint before) {  // 2C5D0
        if (bits.Read(1)) {
            uint n = before & 15;
            bool most = n == 3 || n == 5 || n == 6 || n == 7 || n >= 9;
            return (most ? 15 : 0) | (before & 0xF0000);
        }
        uint pattern = bits.Read(4);
        return bits.Read(1) ? pattern << 16 | pattern : pattern;
    }

    // ---- blocks of 8x8
    // One pass of the transform, on eight lines at once. In 16 bits, like the original: loud details do overflow.
    static void Pass(Eight* c) {  // in 25F20
        Eight s04 = c[0] + c[4], d04 = c[0] - c[4], even = c[2] + (c[2] >> 2) + (c[6] >> 1), odd = (c[2] >> 1) - c[6] - (c[6] >> 2);
        Eight s35 = c[3] + c[5], d35 = c[3] - c[5], p = c[1] + s35, q = c[1] - s35, r = d35 + c[7], t = d35 - c[7];
        Eight o0 = (r >> 2) + p + (p >> 2) - (p >> 4), o1 = t - (t >> 4) - (t >> 2) + q;
        Eight o2 = q - (q >> 2) - (q >> 4) - t, o3 = (p >> 2) - (r + (r >> 2) - (r >> 4));
        Eight e0 = s04 + even, e3 = s04 - even, e1 = d04 + odd, e2 = d04 - odd;
        c[0] = e0 + o0, c[1] = e1 + o1, c[2] = e2 + o2, c[3] = e3 + o3, c[4] = e3 - o3, c[5] = e2 - o2, c[6] = e1 - o1, c[7] = e0 - o0;
    }
    static void Turn(Eight* c) {
        for (int y = 0; y < 8; ++y)
            for (int x = y + 1; x < 8; ++x) {
                short v = c[y][x];
                c[y][x] = c[x][y];
                c[x][y] = v;
            }
    }
    // Reads four blocks' coefficients and turns them into pixels, 16x16 from `out` on. `info` gets each block's.
    void Square(uint pattern, int strength, const unsigned short* quants, const int* means, uint mark, short* out, int stride,
                unsigned short* info, int infoStride) {  // 298D0
        const bool second = (pattern & 0xFFFF0000) != 0;
        quants += (strength & 3) * 64;
        const int shift = strength >> 2 & 31;
        for (int k = 0; k < 4; ++k) {
            Eight c[8] = {};
            short* values = (short*)c;
            int count = 0;
            if (pattern >> k & 1)
                for (int at = 1, near = 0; at < 64; ++at) {
                    if (--near < 1) {
                        byte code = second ? kSkipCodes2[bits.Peek(8)] : kSkipCodes[bits.Peek(9)];
                        bits.Skip(code & 15);
                        int skip = code >> 4;
                        near = 0;
                        if (skip == 13) {  // the next seven come without a gap
                            skip = 0;
                            near = 7;
                        }
                        at += skip < 11 ? skip : skip == 11 ? (int)bits.Read(6) : 64;
                        if (at > 63)
                            break;
                    }
                    int ones = Level() + 1;
                    int level = ones < 4 ? ones : (int)bits.Read(ones - 3) + 2 + (1 << (ones - 3));
                    level = bits.Read(1) ? -level : level;
                    values[kScan[at]] = (short)(((int)((uint)(level * quants[kScan[at]]) << shift) + 64) >> 7);
                    ++count;
                }
            values[0] = (short)(means[k] * 8 + 32);
            info[(k >> 1) * infoStride + (k & 1)] =
                (unsigned short)((means[k] & kMean) | mark | ((count == 0) + (count < 4) + (count < 8)) * kSmoothStep);
            if (count) {
                Pass(c);  // the coefficients lie on their side
                Turn(c);
                Pass(c);
            } else
                for (int y = 7; y >= 0; --y)
                    c[y] = Eight{} + values[0];
            for (int y = 0; y < 8; ++y)
                *(Eight*)(out + ((k >> 1) * 8 + y) * stride + (k & 1) * 8) = c[y] >> 6;
        }
    }

    // ---- means, from those around: 2A390 for 4x4 blocks, 2B890 for 2x2
    void Means(int size, int strength, const int* above, const int* left, int corner, int edges, int nothing, int low, int high,
               int* means) {
        int differences[16] = {};
        if (bits.Read(1)) {
            int scale = kMeanScale[Clamp(strength, 8, 36)];
            for (int i = 0; i < size * size; ++i)
                if (int v = Extended(Level())) {
                    v = (v * scale + 512) >> 10;
                    differences[i] = bits.Read(1) ? -v : v;
                }
        }
        for (int i = 0; i < size * size; ++i) {
            int x = (i & 1) | (i >> 1 & 2), y = (i >> 1 & 1) | (i >> 2 & 2);
            int k = y * size + x, expected = nothing;
            bool hasLeft = x || !(edges & kLeft), hasAbove = y || !(edges & kTop);
            int l = x ? means[k - 1] : hasLeft ? left[y] : 0, a = y ? means[k - size] : hasAbove ? above[x] : 0;
            if (hasLeft && hasAbove) {
                int c = x && y ? means[k - size - 1] : x ? above[x - 1] : y ? left[y - 1] : corner;
                expected = Clamp(l + a - c, Min(Min(l, a), c), Max(Max(l, a), c));
            } else if (hasLeft)
                expected = l;
            else if (hasAbove)
                expected = a;
            means[k] = Clamp((short)(expected + differences[i]), low, high);
        }
    }
    // The mean of 8x8 pixels, as 25800 has it: rounded up at each step.
    static int PixelMean(const VideoPlane& p, int x, int y) {
        int sum = 0;
        const byte* at = p.pixels + y * p.stride + x;
        for (int i = 0; i < 8; ++i, ++at) {
            int v[8];
            for (int k = 0; k < 8; ++k)
                v[k] = at[k * p.stride];
            for (int n = 8; n > 1; n /= 2)
                for (int k = 0; k < n / 2; ++k)
                    v[k] = (v[2 * k] + v[2 * k + 1] + 1) >> 1;
            sum += v[0];
        }
        return sum;
    }
    int MeanAt(int plane, int x, int y) const {  // of the 8x8 at x, y in blocks
        const int stride = plane ? columns * 2 : columns * 4;
        const uint i = info[plane][y * stride + x];
        return i & kAnew ? Mean(i) : PixelMean(to[plane], x * 8, y * 8);
    }

    void Anew(int plane, int column, int row, int edges, int strength, uint pattern) {  // 2C870, 2CAF0
        const int size = plane ? 2 : 4, x0 = column * size, y0 = row * size;
        int above[4], left[4], corner = 0, means[16];
        alignas(16) short pixels[32 * 32];
        for (int i = 0; i < size; ++i) {
            above[i] = edges & kTop ? 0 : MeanAt(plane, x0 + i, y0 - 1);
            left[i] = edges & kLeft ? 0 : MeanAt(plane, x0 - 1, y0 + i);
        }
        if (!edges)
            corner = MeanAt(plane, x0 - 1, y0 - 1);
        Means(size, strength, above, left, corner, edges, 1024, 0, 2047, means);
        Squares(plane, column, row, strength, pattern, plane ? kIntraColor : kIntraLuma, means, kAnew, pixels);
        const VideoPlane& p = to[plane];
        byte* out = p.pixels + y0 * 8 * p.stride + x0 * 8;
        for (int y = 0; y < size * 8; ++y, out += p.stride)
            for (int x = 0; x < size * 8; x += 16)
                Store(out + x, Pack(*(const Eight*)(pixels + y * 32 + x), *(const Eight*)(pixels + y * 32 + x + 8)));
    }
    void Squares(int plane, int column, int row, int strength, uint pattern, const unsigned short* quants, const int* means, uint mark,
                 short* pixels) {
        const int size = plane ? 2 : 4, stride = columns * size;
        unsigned short* at = info[plane] + row * size * stride + column * size;
        for (int s = 0; s < (plane ? 1 : 4); ++s) {
            int bx = (s & 1) * 2, by = s & 2;
            const int four[4] = {means[by * size + bx], means[by * size + bx + 1], means[(by + 1) * size + bx], means[(by + 1) * size + bx + 1]};
            Square(pattern >> 4 * s, strength, quants, four, mark, pixels + by * 8 * 32 + bx * 8, 32, at + by * stride + bx, stride);
        }
    }

    // ---- movement
    void Vectors(Macroblock* m, int edges, bool coded) {  // 2BD50, and 3A490 for what is made anew
        const int count = !coded ? 0 : bits.Read(1) ? 1 : 4;
        const Macroblock *up = m - columns, *left = m - 1, *upLeft = up - 1;
        for (int c = 0; c < 2; ++c) {
            int d[4] = {}, v[4];
            for (int i = 0; i < count; ++i)
                d[i] = Movement();
            auto of = [c](const Macroblock* b, int i) { return b->move[i].at[c]; };
            if (count == 1) {
                int e = edges == (kTop | kLeft) ? 0
                        : edges & kTop          ? Median(of(left, 3), of(left, 1), of(left, 0))
                        : edges & kLeft         ? Median(of(up, 3), of(up, 2), of(up, 0))
                                                : Median(of(upLeft, 3), of(up, 2), of(left, 1));
                v[0] = v[1] = v[2] = v[3] = e + d[0];
            } else if (edges == (kTop | kLeft)) {
                v[0] = d[0];
                v[1] = v[0] + d[1];
                v[2] = v[0] + d[2];
            } else if (edges & kTop) {
                v[0] = Median(of(left, 0), of(left, 1), of(left, 3)) + d[0];
                v[2] = Median(v[0], of(left, 1), of(left, 3)) + d[2];
                v[1] = Median(v[0], v[2], of(left, 1)) + d[1];
            } else if (edges & kLeft) {
                v[0] = Median(of(up, 0), of(up, 2), of(up, 3)) + d[0];
                v[1] = Median(v[0], of(up, 2), of(up, 3)) + d[1];
                v[2] = Median(v[0], v[1], of(up, 2)) + d[2];
            } else {
                v[0] = Median(of(left, 1), of(up, 2), of(upLeft, 3)) + d[0];
                v[1] = Median(v[0], of(up, 2), of(up, 3)) + d[1];
                v[2] = Median(v[0], of(left, 1), of(left, 3)) + d[2];
            }
            if (count != 1)
                v[3] = Median(v[0], v[1], v[2]) + d[3];
            for (int i = 0; i < 4; ++i)
                m->move[i].at[c] = v[i];
        }
    }
    static uint Inside(uint at, uint size, bool new_) {  // in 358A0. Positions in half pixels
        const uint odd = at & 1, last = size * 2 - (odd ? 42 : 32);
        if (new_) {
            const uint first = odd ? 5 : 0;
            if (last < at - first)
                at = first + ((int)at < (int)first ? 0 : last);
        } else {
            const uint first = odd ? 4 : 0;
            if (last < at - first)
                at = at < first ? first : last;
        }
        return at;
    }
    static Eight Six(Eight a, Eight b, Eight c, Eight d, Eight e, Eight f) {  // 28B50, 28CE0
        return (((a + f) >> 1) + (((c + d) * 19) >> 1) - ((b + e) << 1) + 8) >> 4;
    }
    static void MoveLuma(const VideoPlane& p, uint x, uint y, byte* out) {  // 16x16 to a stride of 32
        const byte* at = p.pixels + (y >> 1) * p.stride + (x >> 1);
        if (!((x | y) & 1)) {
            for (int j = 0; j < 16; ++j)
                Store(out + j * 32, Load(at + j * p.stride));
            return;
        }
        Eight half[21][2];
        const int rows = y & 1 ? 21 : 16;
        at -= y & 1 ? 2 * p.stride : 0;
        for (int j = 0; j < rows; ++j, at += p.stride)
            for (int i = 0; i < 2; ++i) {
                auto from = [&](int k) { return i ? High(Load(at + k)) : Low(Load(at + k)); };
                half[j][i] = x & 1 ? Six(from(-2), from(-1), from(0), from(1), from(2), from(3)) : from(0);
            }
        for (int j = 0; j < 16; ++j) {
            Eight v[2];
            for (int i = 0; i < 2; ++i)
                v[i] = y & 1 ? Six(half[j][i], half[j + 1][i], half[j + 2][i], half[j + 3][i], half[j + 4][i], half[j + 5][i]) : half[j][i];
            Store(out + j * 32, Pack(v[0], v[1]));
        }
    }
    static void MoveColor(const VideoPlane& p, uint x, uint y, byte* out) {  // 8x8 to a stride of 32; quarter pixels
        const byte* at = p.pixels + (y >> 2) * p.stride + (x >> 2);
        const int fx = x & 3, fy = y & 3, right = fx ? 1 : 0, below = fy ? p.stride : 0;
        for (int j = 0; j < 8; ++j, at += p.stride)
            for (int i = 0; i < 8; ++i)
                out[j * 32 + i] = (byte)(((at[i] * (4 - fx) + at[i + right] * fx) * (4 - fy)
                                             + (at[i + below] * (4 - fx) + at[i + below + right] * fx) * fy + 8) >> 4);
    }

    // What is added is smoothed between its blocks: 2CD20, 2CDC0.
    static void Smooth(short* p, int across, int along, uint a, uint b) {
        if ((a | b) < kSmoothStep || ((a & b) >= kSmooth && (a ^ 0x800) - (b ^ 0x800) + 0x20 <= 0x40))
            return;
        a >>= 13;
        b >>= 13;
        for (int i = 0; i < 8; ++i, p += along) {
            int d = p[0] - p[-across], far_ = (d + 4) >> 3, near_ = (d + 2) >> 2;
            p[-2 * across] = (short)(p[-2 * across] + (a > 1 ? far_ : 0));
            p[-across] = (short)(p[-across] + (a ? near_ : 0));
            p[0] = (short)(p[0] - (b ? near_ : 0));
            p[across] = (short)(p[across] - (b > 1 ? far_ : 0));
        }
    }
    void Add(int plane, int column, int row, int strength, uint pattern, uint flags, byte* predicted) {  // 2CED0, 2D410
        const int size = plane ? 2 : 4, stride = columns * size;
        int means[16];
        alignas(16) short pixels[32 * 32];
        Means(size, strength, nullptr, nullptr, 0, kTop | kLeft, 0, -1023, 1023, means);
        Squares(plane, column, row, strength, pattern, kInter, means, 0, pixels);
        const unsigned short* at = info[plane] + row * size * stride + column * size;
        for (int y = 0; y < size && !(flags & 0x4000); ++y)
            for (int x = 1; x < size; ++x)
                Smooth(pixels + y * 8 * 32 + x * 8, 1, 32, at[y * stride + x - 1], at[y * stride + x]);
        for (int y = 1; y < size && !(flags & 0x8000); ++y)
            for (int x = 0; x < size; ++x)
                Smooth(pixels + y * 8 * 32 + x * 8, 32, 1, at[(y - 1) * stride + x], at[y * stride + x]);
        for (int y = 0; y < size * 8; ++y)
            for (int x = 0; x < size * 8; x += 16) {
                const Sixteen v = Load(predicted + y * 32 + x);
                const Eight* add = (const Eight*)(pixels + y * 32 + x);
                Store(predicted + y * 32 + x, Pack(Low(v) + add[0], High(v) + add[1]));
            }
    }
    void Forget(int column, int row) {  // the macroblock's blocks are nothing special
        for (int plane = 0; plane < 3; ++plane) {
            const int size = plane ? 2 : 4, stride = columns * size;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    info[plane][(row * size + y) * stride + column * size + x] = 0;
        }
    }

    static void Copy(const VideoPlane& from, const VideoPlane& to, int x, int y, int size) {
        for (int j = y; j < y + size; ++j)
            for (int i = x; i < x + size; i += 16)
                Store(to.pixels + j * to.stride + i, Load(from.pixels + j * from.stride + i));
    }

    void Block(int column, int row, int edges, uint flags) {
        Macroblock* m = blocks + row * columns + column;
        for (int i = 0; i < 2; ++i)  // the strengths that are likely
            m->strength[i] = edges & kTop    ? edges & kLeft ? 16 : m[-1].strength[i]
                             : edges & kLeft ? m[-columns].strength[i]
                                             : (byte)Median(m[-columns - 1].strength[i], m[-columns].strength[i], m[-1].strength[i]);
        const int kind = key ? (int)kIntra : Kind_();
        if (kind == kIntra) {
            m->strength[0] = (byte)Strength(m->strength[0]);
            for (int plane = 0; plane < 3; ++plane) {
                uint& pattern = patterns[0][plane];
                pattern = plane ? ColorPattern(pattern) : LumaPattern(pattern);
                Anew(plane, column, row, edges, m->strength[0], pattern);
            }
            if (!key)
                Vectors(m, edges, false);
            return;
        }
        Forget(column, row);
        if (kind == kSame) {
            for (Vector& v : m->move)
                v.at[0] = v.at[1] = 0;
            for (int plane = 0; plane < 3; ++plane)
                Copy(from[plane], to[plane], column * (plane ? 16 : 32), row * (plane ? 16 : 32), plane ? 16 : 32);
            return;
        }
        Vectors(m, edges, true);
        byte predicted[3][32 * 32];
        for (int i = 0; i < 4; ++i) {
            const int x = i & 1, y = i >> 1;
            const uint mx = Inside((uint)((column * 2 + x) * 32 + m->move[i].at[0]), from[0].width, (flags & 0x20000) != 0);
            const uint my = Inside((uint)((row * 2 + y) * 32 + m->move[i].at[1]), from[0].height, (flags & 0x20000) != 0);
            MoveLuma(from[0], mx, my, predicted[0] + y * 16 * 32 + x * 16);
            MoveColor(from[1], mx, my, predicted[1] + y * 8 * 32 + x * 8);
            MoveColor(from[2], mx, my, predicted[2] + y * 8 * 32 + x * 8);
        }
        if (kind == kAdded) {
            m->strength[1] = (byte)Strength(m->strength[1]);
            for (int plane = 0; plane < 3; ++plane) {
                uint& pattern = patterns[1][plane];
                if (plane == 1 && !bits.Read(1)) {
                    patterns[1][1] = patterns[1][2] = 0;
                    break;
                }
                pattern = plane ? ColorPattern(pattern) : LumaPattern(pattern);
                Add(plane, column, row, m->strength[1], pattern, flags, predicted[plane]);
            }
            Forget(column, row);  // it counted only between its own blocks
        }
        for (int plane = 0; plane < 3; ++plane) {
            const VideoPlane& p = to[plane];
            const int size = plane ? 16 : 32;
            Copy({predicted[plane], 32, 32, 32}, {p.pixels + row * size * p.stride + column * size, size, size, p.stride}, 0, 0, size);
        }
    }

    // ---- after all macroblocks. The original does this as it goes, some way behind; the result is the same.
    bool IsAnew(int column, int row) const { return info[0][row * 4 * columns * 4 + column * 4] & kAnew; }

    template <class T>
    static void Ramp(T before, T at, T after, T (&out)[8]) {  // in 243A0: a curve through three means
        const T a = before - at, b = after - at;
        out[0] = at + ((a * 13) >> 5);
        out[1] = at + ((a * 9) >> 5) + (b >> 7);
        out[2] = at + ((a * 3) >> 4) + (b >> 5);
        out[3] = at + ((a * 7) >> 6) + (b >> 4);
        out[4] = at + ((b * 7) >> 6) + (a >> 4);
        out[5] = at + ((b * 3) >> 4) + (a >> 5);
        out[6] = at + ((b * 9) >> 5) + (a >> 7);
        out[7] = at + ((b * 13) >> 5);
    }
    static Eight Row(int left, int middle, int right) {
        int v[8];
        Ramp(left + 4, middle + 4, right + 4, v);
        return Eight{(short)v[0], (short)v[1], (short)v[2], (short)v[3], (short)v[4], (short)v[5], (short)v[6], (short)v[7]};
    }
    // Blocks that are only a mean become a soft transition to those around that are that too and not far from it.
    void FillFlat(int plane, int threshold) {
        const VideoPlane& p = to[plane];
        const int wide = p.width / 8, high = p.height / 8, stride = columns * (plane ? 2 : 4);
        const uint flat = kAnew | kSmooth;
        for (int y = 0; y < high; ++y)
            for (int x = 0; x < wide; ++x) {
                const unsigned short* at = info[plane] + y * stride + x;
                if ((*at & flat) != flat)
                    continue;
                const int mean = Mean(*at);
                auto near_ = [&](int dx, int dy, int otherwise) {
                    if (x + dx < 0 || x + dx >= wide)
                        return otherwise;
                    dy = y + dy < 0 || y + dy >= high ? 0 : dy;  // beyond the top and the bottom it is as here
                    const uint i = at[dy * stride + dx];
                    const int off = Mean(i) - mean;
                    return (i & flat) == flat && off < threshold && -off < threshold ? Mean(i) : otherwise;
                };
                const int left = near_(-1, 0, mean), right = near_(1, 0, mean);
                Eight lines[8];
                Ramp(Row(near_(-1, -1, left), near_(0, -1, mean), near_(1, -1, right)), Row(left, mean, right),
                     Row(near_(-1, 1, left), near_(0, 1, mean), near_(1, 1, right)), lines);
                for (int k = 0; k < 8; ++k)
                    StoreHalf(p.pixels + (y * 8 + k) * p.stride + x * 8, lines[k] >> 3);
            }
    }
    static void SoftenEdge(byte* p, int across, int along, uint a, uint b) {  // 254A0, 25290
        if (a == 3 && b == 3)
            return;
        if (along == 1) {
            Eight v[4];
            for (int k = 0; k < 4; ++k)
                v[k] = LoadHalf(p + (k - 2) * across);
            const Eight d = v[2] - v[1], far_ = (2 * d + 8) >> 4, near_ = (4 * d + 8) >> 4;
            if (a > 1)
                StoreHalf(p - 2 * across, v[0] + far_);
            if (a)
                StoreHalf(p - across, v[1] + near_);
            if (b)
                StoreHalf(p, v[2] - near_);
            if (b > 1)
                StoreHalf(p + across, v[3] - far_);
            return;
        }
        for (int i = 0; i < 8; ++i, p += along) {
            const int d = p[0] - p[-1], far_ = (2 * d + 8) >> 4, near_ = (4 * d + 8) >> 4;
            if (a > 1)
                p[-2] = Pixel(p[-2] + far_);
            if (a)
                p[-1] = Pixel(p[-1] + near_);
            if (b)
                p[0] = Pixel(p[0] - near_);
            if (b > 1)
                p[1] = Pixel(p[1] - far_);
        }
    }
    static bool Apart(const Vector& a, const Vector& b) {
        return (uint)(a.at[0] - b.at[0] + 1) > 2 || (uint)(a.at[1] - b.at[1] + 1) > 2;
    }
    // The edges between blocks, in one direction.
    void Soften(int plane, bool down) {
        const VideoPlane& p = to[plane];
        const int size = plane ? 2 : 4, stride = columns * size, step = down ? stride : 1;
        for (int y = down; y < p.height / 8; ++y)
            for (int x = !down; x < p.width / 8; ++x) {
                const int column = x / size, row = y / size, inX = x % size, inY = y % size, in = down ? inY : inX;
                const Macroblock* m = blocks + row * columns + column;
                const Macroblock* other = in ? m : down ? m - columns : m - 1;
                const unsigned short* at = info[plane] + y * stride + x;
                uint a, b;
                if (IsAnew(column, row) || (!in && (down ? IsAnew(column, row - 1) : IsAnew(column - 1, row)))) {
                    a = at[-step] >> 13 & 3;
                    b = at[0] >> 13 & 3;
                } else {
                    if (in % (size / 2))
                        continue;  // only between vectors, if they differ
                    const int here = (inX >= size / 2 ? 1 : 0) | (inY >= size / 2 ? 2 : 0), bit = down ? 2 : 1;
                    if (!Apart(m->move[here], other->move[here ^ bit]))
                        continue;
                    a = b = 2;
                }
                SoftenEdge(p.pixels + y * 8 * p.stride + x * 8, down ? p.stride : 1, down ? 1 : p.stride, a, b);
            }
    }

    void Slice(int first, int last, uint flags) {
        for (int row = first; row < last; ++row) {
            for (int i = 0; i < 4; ++i)
                kinds[i] = "\2\3\1"[i];
            for (auto& p : patterns)
                p[0] = p[1] = p[2] = 0;
            for (int column = 0; column < columns; ++column)
                Block(column, row, (row == first ? kTop : 0) | (column ? 0 : kLeft), flags);
        }
    }
};

bool Bink2Video::Start(int width, int height) {
    const int w = (width + 31) & ~31, h = (height + 15) & ~15, rows = (h + 31) / 32, columns = w / 32;
    if (h < 32)  // vectors couldn't be kept inside
        return false;
    const uint picture = w * rows * 32 * 3 / 2;
    m_memory = (byte*)VideoAlloc(picture * 2);
    m_work = (byte*)VideoAlloc(columns * rows * (sizeof(Macroblock) + 24 * sizeof(short)));
    if (!m_memory || !m_work)
        return false;
    byte* at = m_memory;
    for (auto& planes : m_planes)
        for (int i = 0; i < 3; ++i) {
            VideoPlane& p = planes[i];
            p.width = p.stride = i ? w / 2 : w;
            p.height = i ? h / 2 : h;
            p.pixels = at;
            at += p.stride * rows * (i ? 16 : 32);
        }
    return true;
}

void Bink2Video::Stop() {
    VideoFree(m_memory);
    VideoFree(m_work);
    m_memory = m_work = nullptr;
}

void Bink2Video::Repeat() {
    const VideoPlane *from = m_planes[m_shown], *to = m_planes[m_shown ^ 1];
    m_shown ^= 1;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < to[i].stride * to[i].height; ++k)
            to[i].pixels[k] = from[i].pixels[k];
}

bool Bink2Video::Decode(const byte* packet, uint size, bool key) {
    const uint flags = size < 8 ? 0 : Word(packet);
    if (!(flags & 0x2000)) {  // how older files are coded isn't known here
        Repeat();
        return false;
    }
    Decoder d(packet, size);
    d.from = m_planes[m_shown];
    d.to = m_planes[m_shown ^= 1];
    d.key = key;
    d.columns = d.to[0].width / 32;
    const int rows = (d.to[0].height + 31) / 32;
    d.blocks = (Macroblock*)m_work;
    d.info[0] = (unsigned short*)(d.blocks + rows * d.columns);
    d.info[1] = d.info[0] + rows * d.columns * 16;
    d.info[2] = d.info[1] + rows * d.columns * 4;
    const int slices = rows > 2 ? 2 : 1, middle = slices == 2 ? rows / 2 : rows;
    d.bits.Seek(64);
    if (flags & 0x10000)
        return false;
    d.Slice(0, middle, flags);
    if (slices == 2) {
        d.bits.Seek(Word(packet + 4) * 8);
        d.Slice(middle, rows, flags);
    }
    for (int plane = 0; plane < 3; ++plane) {
        d.FillFlat(plane, (int)(flags & 0xFF) * 8);
        if (!(flags & 0x4000))
            d.Soften(plane, false);
        if (!(flags & 0x8000))
            d.Soften(plane, true);
    }
    return true;
}
