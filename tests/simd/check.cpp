#define FC4_SIMD_COMPARE 1
#include <algorithm>
#include "simd/occlusion.h"
#include "simd/vertex_bounds.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#include "code/core/math/transforms.cpp"
#include "code/core/math/rigid.cpp"
#include "input/key_batch.h"
#include "vulkan/pipeline_slot.h"
#include "vulkan/upload_rows.h"

#include "video/bink1_video.cpp"

void* VideoAlloc(unsigned long long size) { return std::calloc(1, size); }
void VideoFree(void* p) { std::free(p); }

void Reference(float*, const float*, const float*, const float*, const float*);
static std::mt19937 rng(4404);
static float Sample() { return std::uniform_real_distribution<float>(-10, 10)(rng); }

static void Math() {
    for (int n = 0; n < 10000; ++n) {
        float left[16], right[16], xyz[3], rotation[4];
        for (float& f : left) f = Sample();
        for (float& f : right) f = Sample();
        for (float& f : xyz) f = n % 10 ? Sample() : -0.0f;
        for (float& f : rotation) f = Sample();
        if (n == 0)
            std::memset(left, 0, sizeof(left));
        float expected[99];
        Reference(expected, left, right, xyz, rotation);
        Matrix a, b;
        __builtin_memcpy(static_cast<void*>(a.m), left, 64);
        __builtin_memcpy(static_cast<void*>(b.m), right, 64);
        Vec v(xyz[0], xyz[1], xyz[2]);
        int at = 0;
        auto check = [&](const auto& value) {
            assert(!std::memcmp(expected + at, &value, sizeof(value)));
            at += sizeof(value) / 4;
        };
        check(a * b);
        Matrix t = a;
        t *= b;
        check(t);
        t = a;
        t *= t;
        check(t);
        check(a.TransformVector(v));
        check(a.TransformPoint(v));
        check(a.TransformPointHomogenous4(v));
        check(a.InvTransformVector(v));
        check(a.InvTransformPoint(v));
        a.TransformPoint(v, v);
        check(v);
        a.SetOrthogonalInverse();
        check(a);
        a.SetFromQuaternion({rotation[0], rotation[1], rotation[2], rotation[3]}, v);
        check(a);
        assert(at == 99);

        Rigid x, y, result;
        x.q = {rotation[0], rotation[1], rotation[2], rotation[3]};
        x.v = {xyz[0], xyz[1], xyz[2]};
        y.q = {Sample(), Sample(), Sample(), Sample()};
        y.v = {Sample(), Sample(), Sample()};
        Rigid stock = x * y;
        assert(RigidProduct(&x, &result, &y) == &result);
        assert(!std::memcmp(&stock, &result, 28));
        stock = x;
        stock.SetInverse();
        assert(RigidInverse(&x) == &x);
        assert(!std::memcmp(&stock, &x, 28));
    }
}

static void Keyboard() {
    RawInput::Switch control[256] = {}, history[256] = {};
    unsigned counters[256];
    unsigned char keys[256];
    for (auto& counter : counters)
        counter = 0xfffffff0u;
    for (int frame = 0; frame < 4096; ++frame) {
        for (auto& counter : counters)
            if (!(rng() % 5)) counter += rng() % 8;
        RawInput::AdvanceKeys(history, counters, keys);
        for (int i = 0; i < 256; ++i) {
            assert(keys[i] == (control[i].Next(counters[i]) ? 128 : 0));
            assert(history[i].seen == control[i].seen);
        }
    }
}

static void Textures() {
    for (unsigned bytes : {1, 3, 16, 31, 32, 33, 64, 96, 128, 256, 480, 512, 513, 1024, 4096})
        for (unsigned rows : {1, 2, 19})
            for (unsigned depth : {1, 3})
                for (unsigned pad : {0, 1, 31, 64})
                    for (unsigned gap : {0, 17}) {
                        unsigned pitch = bytes + pad, stride = pitch * rows + gap;
                        std::vector<unsigned char> src((depth-1)*stride + (rows-1)*pitch + bytes + 1);
                        std::vector<unsigned char> out(bytes*rows*depth + 3, 43);
                        for (auto& v : src) v = rng();
                        UploadRows::Copy(out.data()+3, src.data()+1, bytes, rows, depth, pitch, stride);
                        for (unsigned z = 0; z < depth; ++z)
                            for (unsigned y = 0; y < rows; ++y)
                                assert(!std::memcmp(out.data()+3+(z*rows+y)*bytes, src.data()+1+z*stride+y*pitch, bytes));
                        assert(out[2] == 43);
                    }
}

static void Slots() {
    unsigned char key[88] = {};
    unsigned empty = PipelineSlot::Hash88(key);
    for (auto& byte : key) {
        for (int i = 0; i < 8; ++i) {
            byte = 1 << i;
            assert(PipelineSlot::Hash88(key) != empty);
        }
        byte = 0;
    }
    bool used[32768] = {};
    unsigned probes = 0;
    for (unsigned i = 0; i < 16384; ++i) {
        std::memcpy(key, &i, 4);
        unsigned slot = PipelineSlot::Hash88(key) & 32767;
        while (used[slot]) {
            slot = (slot + 1) & 32767;
            ++probes;
        }
        used[slot] = true;
    }
    assert(probes < 16384);
    std::printf("Pipeline table at 50%% occupancy, %u extra probes for 16384 keys\n", probes);
}

static void VideoBlocks() {
    short coefficients[64];
    unsigned char stock[64], packed[64];
    for (int i = 0; i < 10000; ++i) {
        for (int j = 0; j < 64; ++j)
            coefficients[j] = i % 3 == 0 && j >= 8 ? 0 : static_cast<short>(rng());
        const int* weights = (i & 1 ? kIntraQuant : kInterQuant) + 64 * ((i / 2) % 16);
        Simd::wide = false;
        Inverse(coefficients, weights, stock);
        Simd::wide = true;
        Inverse(coefficients, weights, packed);
        assert(!std::memcmp(stock, packed, 64));
    }
}

static void DepthBuffers() {
    using namespace Occlusion;
    for (int pass = 0; pass < 64; ++pass) {
        std::vector<unsigned> a(Count + 1), b(Count + 2), depth(Count), low(Tiles), high(Tiles);
        for (auto& item : a) item = rng();
        for (auto& item : b) item = rng();
        a[1] = 0xffffffffu;
        b[2] = 0x80000000u;
        b.back() = 0;
        const unsigned* first = a.data() + 1;
        const unsigned* second = b.data() + 2;
        std::vector<unsigned> reference(Count);
        for (int i = 0; i < Count; ++i)
            reference[i] = std::min(first[i], second[i]);
        auto verify = [&](const unsigned* result) {
            assert(!std::memcmp(result, reference.data(), Count * 4));
            for (int i = 0; i < Tiles; ++i) {
                auto start = reference.begin() + i * PerTile;
                auto bounds = std::minmax_element(start, start + PerTile);
                assert(low[i] == *bounds.first && high[i] == *bounds.second);
            }
        };
        Run(first, second, depth.data(), nullptr, nullptr);
        Run(depth.data(), nullptr, depth.data(), low.data(), high.data());
        verify(depth.data());
        auto* alias = pass & 1 ? a.data() + 1 : b.data() + 2;
        Run(first, second, alias, low.data(), high.data());
        verify(alias);
    }
}

static void PhysicsBounds() {
    using namespace VertexBounds;
    const Box empty = Vectors(nullptr, 0);
    unsigned words[8];
    std::memcpy(words, &empty, sizeof(words));
    for (int i = 0; i < 8; ++i)
        assert(words[i] == (i < 4 ? 0x7f7fffeeu : 0xff7fffeeu));
    for (int n = 1; n <= 513; ++n) {
        for (int stride : {12, 16, 20, 32}) {
            // No padding after the last xyz vertex. Vectors have four valid lanes.
            const int width = stride == 16 ? 16 : 12;
            std::vector<Byte> data((n - 1) * stride + width + 1);
            Byte* p = data.data() + 1;
            for (int i = 0; i < n; ++i) {
                const Four vertex{Sample(), Sample(), Sample(), Sample()};
                std::memcpy(p + i * stride, &vertex, width);
            }
            auto verify = [&] {
                const Box expected = Ordered(p, n, stride);
                const Box actual = stride == 16 ? Vectors(p, n) : Strided(p, n, stride);
                assert(!std::memcmp(&expected, &actual, sizeof(Box)));
            };
            verify();
            for (int i = 0; i < n; ++i) {
                const unsigned bits = i % 3 == 1 ? 0x80000000u : 0;
                std::memcpy(p + i * stride, &bits, 4);
            }
            verify();
            // Exercise exceptional inputs independently. A negative zero must
            // not hide a broken NaN check by already selecting the ordered loop.
            for (int i = 0; i < n; ++i) {
                const unsigned bits = i & 1 ? 0xff800000u : 0x7f800000u;
                std::memcpy(p + i * stride, &bits, 4);
            }
            verify();
            const unsigned nan = 0x7fc12345u;
            std::memcpy(p + (n / 2) * stride + 4, &nan, 4);
            verify();
        }
    }
}

int main() {
    DepthBuffers();
    PhysicsBounds();
    Math();
    Textures();
    Keyboard();
    std::puts("Baseline occlusion, physics bounds, transforms, keyboard and uploads passed");
    if (Simd::HasAVX2()) {
        Simd::wide = true;
        DepthBuffers();
        PhysicsBounds();
        Math();
        Textures();
        Slots();
        VideoBlocks();
        std::puts("AVX2 occlusion, physics bounds, transforms, uploads, pipeline slots and video blocks passed");
    }
}
