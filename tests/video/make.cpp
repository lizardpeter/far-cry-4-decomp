// Makes a Bink 1 file of random pictures: make <out.bik> <width> <height> <frames> <seed>. No sound.
#include <cstdio>
#include <cstdlib>
#include <cstring>
static bool g_damaged;
#define VIDEO_DAMAGED() (g_damaged = true)
#define private public
#include "../../enhanced/video/bink1_video.cpp"
#undef private

void* VideoAlloc(unsigned long long size) { return calloc(1, size); }
void VideoFree(void* memory) { free(memory); }

typedef std::vector<unsigned char> Bytes;
static void Put(Bytes& out, unsigned int v) {
    for (int i = 0; i < 4; ++i)
        out.push_back((unsigned char)(v >> (8 * i)));
}
static void Add(Bytes& out, const Bytes& more) { out.insert(out.end(), more.begin(), more.end()); }

int main(int, char** a) {
    const int width = atoi(a[2]), height = atoi(a[3]), frames = atoi(a[4]);
    unsigned int seed = atoi(a[5]) * 1000003u, tries = 0;
    Bink1Video video;
    video.Start(width, height, true);
    std::vector<Bytes> packets;
    for (int f = 0; f < frames; ++f) {
        const VideoPlane *from = video.m_planes[video.m_shown], *to = video.m_planes[video.m_shown ^= 1];
        auto plane = [&](int i) {
            const VideoPlane before = to[i];
            Bytes kept(before.pixels, before.pixels + before.stride * before.height);
            for (;; ++tries) {  // random kinds of block are often no kinds at all, and lists run dry: again, until it is good
                ++seed;
                Bytes made[2], packet;
                // Nothing comes before the first picture, and only one before the second, but blocks can be left as they
                // were in either buffer: what those hold mustn't show, or it would be another picture after a jump.
                for (int fill = 0; fill < (f < 2 ? 2 : 1); ++fill) {
                    if (f < 2)
                        memset(before.pixels, fill ? 0xA5 : 0x3C, kept.size());
                    if (!f)
                        memset(from[i].pixels, fill ? 0x5A : 0xC3, kept.size());
                    Bits bits(seed);
                    Bink1Video::PlaneDecoder d(bits, 0, to[i], from[i], video.m_work);
                    g_damaged = false;
                    if (!d.Decode() || g_damaged || d.colors.at > d.colors.end || d.runs.at > d.runs.end || d.kinds.at > d.kinds.end)
                        break;
                    made[fill].assign(before.pixels, before.pixels + kept.size());
                    packet = bits.Bytes();
                }
                if (!made[0].empty() && (f >= 2 || made[0] == made[1]))
                    return packet;
                memcpy(before.pixels, kept.data(), kept.size());
            }
        };
        Bytes packet, alpha = plane(kPlaneA), y = plane(kPlaneY);
        Put(packet, 4 + (unsigned int)alpha.size());
        Add(packet, alpha);
        Put(packet, 4 + (unsigned int)y.size());
        Add(packet, y);
        Add(packet, plane(kPlaneU));
        Add(packet, plane(kPlaneV));
        packets.push_back(packet);
    }
    unsigned int largest = 0, at = 44 + 4 * (frames + 1), size = at;
    for (auto& p : packets) {
        size += (unsigned int)p.size();
        largest = p.size() > largest ? (unsigned int)p.size() : largest;
    }
    Bytes file = {'B', 'I', 'K', 'i'};
    for (unsigned int v : {size - 8, (unsigned int)frames, largest, (unsigned int)frames, (unsigned int)width, (unsigned int)height, 30u, 1u, 0x100000u, 0u})
        Put(file, v);
    for (int f = 0; f <= frames; ++f) {
        Put(file, at | (f == 0));
        at += f < frames ? (unsigned int)packets[f].size() : 0;
    }
    for (auto& p : packets)
        Add(file, p);
    FILE* out = fopen(a[1], "wb");
    fwrite(file.data(), 1, file.size(), out);
    fclose(out);
    fprintf(stderr, "%u tries\n", tries);
    return 0;
}
