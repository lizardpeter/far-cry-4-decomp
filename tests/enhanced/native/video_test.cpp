// enhanced/video beside the original library: decodes a Bink file with both and compares every picture and every sample.
//
//     video_test.exe <file.bik> [frames]       in a folder with the game's bink2w64.dll
//
//     video_test.exe <file.bik> play           in the game's `bin`, with the enhanced DLL: through the game's own imports
//
// Without a file it has nothing to do: videos are the game's and aren't in the repository (tests/video has made-up ones).
#include "fc4_win32.h"
#include "video/bink1_video.h"
#include "video/bink2_video.h"
#include "video/bink_audio.h"
#include "video/bink_file.h"

FC4_WINAPI void ExitProcess(uint32 code);
FC4_WINAPI void* GetStdHandle(uint32 which);
FC4_WINAPI int WriteFile(void* file, const void* data, uint32 size, uint32* written, void* overlapped);
FC4_WINAPI int ReadFile(void* file, void* data, uint32 size, uint32* got, void* overlapped);
FC4_WINAPI uint32 GetFileSize(void* file, uint32* high);
FC4_WINAPI void* LoadLibraryW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);
FC4_WINAPI int QueryPerformanceCounter(long long* count);
FC4_WINAPI int QueryPerformanceFrequency(long long* count);
FC4_WINAPI char* GetCommandLineA();
FC4_WINAPI int CloseHandle(void* handle);
FC4_WINAPI void Sleep(uint32 milliseconds);
FC4_WINAPI void* GetProcessHeap();
FC4_WINAPI void* HeapAlloc(void* heap, uint32 flags, uint64 size);
FC4_WINAPI int HeapFree(void* heap, uint32 flags, void* memory);
FC4_WINAPI void* CreateFileA(const char* name, uint32 access, uint32 share, void* security, uint32 how, uint32 flags, void* like);
extern "C" __declspec(dllimport) int wsprintfA(char* out, const char* format, ...);

extern "C" {
int _fltused;
void* memcpy(void* to, const void* from, size_t size) {
    for (size_t i = 0; i < size; i++)
        static_cast<volatile char*>(to)[i] = static_cast<const char*>(from)[i];
    return to;
}
void* memset(void* to, int value, size_t size) {
    for (size_t i = 0; i < size; i++)
        static_cast<volatile char*>(to)[i] = char(value);
    return to;
}
}
void* VideoAlloc(uint64 size) { return HeapAlloc(GetProcessHeap(), 8, size); }
void VideoFree(void* memory) {
    if (memory)
        HeapFree(GetProcessHeap(), 0, memory);
}

template <class... A> static void Print(const char* format, A... arguments) {
    char line[1024];
    uint32 written;
    WriteFile(GetStdHandle(0xFFFFFFF5), line, wsprintfA(line, format, arguments...), &written, nullptr);
}

struct Buffers {
    uint32 count, width, height, colorWidth, colorHeight, shown;
    struct {
        uint32 allocate, pad;
        unsigned char* pixels;
        uint32 stride, pad2;
    } planes[2][4];
};
struct Track {
    uint32 rate, bits, channels, most;
};

struct Compare {
    const short* theirs;
    int samples, at, worst;
    uint64 different;
};
static void Samples(void* user, const float* samples, int count, int channels) {
    Compare& c = *static_cast<Compare*>(user);
    for (int i = 0; i < count * channels; i++, c.at++) {
        float v = samples[i] * 32768;
        int ours = v > 32767 ? 32767 : v < -32768 ? -32768 : int(v + (v < 0 ? -0.5f : 0.5f));
        int off = c.at < c.samples ? ours - c.theirs[c.at] : 99999;
        off = off < 0 ? -off : off;
        c.different += off != 0;
        if (off > c.worst)
            c.worst = off;
    }
}
static int g_channels;
static void Out(void* user, const float* samples, int frames) { Samples(user, samples, frames, g_channels); }

static BinkAudio g_audio[BinkFile::kMostTracks];
static Bink1Video g_video;
static Bink2Video g_video2;

static double Now() {
    long long count, frequency;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&frequency);
    return double(count) / double(frequency);
}
static uint32 g_bad;
static void Check(bool ok, const char* what) {
    Print("%s: %s\r\n", ok ? "ok  " : "FAIL", what);
    g_bad += !ok;
}

// The library's functions as FC64.dll has them, by their places in its import table, which begins at 1824F3430.
struct Game {
    void* functions[19];
    template <class R = int, class... A> R Call(int index, A... arguments) const {
        return reinterpret_cast<R (*)(A...)>(functions[index])(arguments...);
    }
    enum { kNext = 2, kGoto = 3, kWait = 4, kOpen = 6, kRealtime = 7, kDo = 8, kSkip = 9, kRegister = 10, kLoop = 11, kInfo = 12,
           kVolume = 14, kClose = 15, kTrack = 16, kIo = 17, kPause = 18 };
};
static const unsigned char* g_file;
static BinkFile* g_bink;
static uint32 g_next;  // the frame that g_video makes next

static void DecodeTo(uint32 frame) {  // counts from 0
    if (frame < g_next || !g_next) {
        g_next = frame;
        while (g_next && !g_bink->IsKey(g_next))
            g_next--;
    }
    for (; g_next <= frame; g_next++) {
        const unsigned char *sound[32], *packet;
        unsigned int sizes[32], size;
        g_bink->Split(g_file + g_bink->FrameStart(g_next), g_bink->FrameSize(g_next), sound, sizes, packet, size);
        if (g_bink->version == BinkFile::kBink2)
            g_video2.Decode(packet, size, g_bink->IsKey(g_next));
        else
            g_video.Decode(packet, size);
    }
}
static bool Same(const Buffers& buffers, uint32 frame) {
    DecodeTo(frame);
    for (int i = 0; i < 3; i++) {
        const VideoPlane& ours = g_bink->version == BinkFile::kBink2 ? g_video2.Plane(i) : g_video.Plane(i);
        auto& plane = buffers.planes[buffers.shown][i];
        for (int y = 0; y < ours.height; y++)
            for (int x = 0; x < ours.width; x++)
                if (ours.pixels[y * ours.stride + x] != plane.pixels[y * plane.stride + x])
                    return false;
    }
    return true;
}

static void Play(const char* path) {
    void* image = LoadLibraryW(L".\\FC64.dll");
    if (!image)
        return Check(false, "FC64.dll loads");
    const Game& game = *reinterpret_cast<Game*>(static_cast<char*>(image) + 0x24F3430);
    static const uint32 kFirst[1] = {g_bink->tracks ? g_bink->track[0].id : 0};
    game.Call<void>(Game::kTrack, uint32(g_bink->tracks != 0), kFirst);
    // One of the engine's files, as for videos inside its archives, with other things before the video.
    void** fileSystem = reinterpret_cast<void** (*)()>(static_cast<char*>(image) + 0x24690)();
    auto member = [&](int offset) { return (*reinterpret_cast<void***>(fileSystem))[offset / 8]; };
    static const char kArchive[] = "video_test.dat";
    const uint32 before = 12345;
    uint32 written;
    void* archive = CreateFileA(kArchive, 0x40000000, 0, nullptr, 2, 0, nullptr);
    WriteFile(archive, g_file, before, &written, nullptr);
    WriteFile(archive, g_file, uint32(g_bink->size), &written, nullptr);
    CloseHandle(archive);
    int engineFile = -1;
    if (fileSystem)
        engineFile = reinterpret_cast<int (*)(void*, const char*, uint32)>(member(0x68))(fileSystem, kArchive, 1);
    Check(engineFile != -1, "the engine opens a file");
    for (int way = 0; way < 3; way++) {
        if (way == 2) {
            if (engineFile == -1)
                break;
            reinterpret_cast<long long (*)(void*, int, long long, int)>(member(0x98))(fileSystem, engineFile, before, 2);
        }
        Print("%s\r\n", way == 2 ? "from inside a file of the engine's" : way ? "from memory" : "from a file");
        const void* name = way == 2 ? reinterpret_cast<void*>(uint64(engineFile)) : way ? static_cast<const void*>(g_file) : path;
        uint32* b = game.Call<uint32*>(Game::kOpen, name, way == 2 ? 0x2A04400u : way ? 0x4004400u : 0x4400u);
        Check(b && b[0] == g_bink->width && b[1] == g_bink->height && b[2] == g_bink->frames && b[3] == 1, "it opens");
        Buffers buffers = {};
        game.Call<void>(Game::kInfo, b, &buffers);
        for (auto& picture : buffers.planes)
            for (int i = 0; i < 3; i++) {
                picture[i].stride = (i ? buffers.colorWidth : buffers.width) + 64;
                picture[i].pixels = static_cast<unsigned char*>(VideoAlloc(uint64(picture[i].stride) * (i ? buffers.colorHeight : buffers.height)));
            }
        game.Call<void>(Game::kRegister, b, &buffers);
        g_next = 0;

        // As CBinkRenderResourceBase::Update: several frames at once if it is late.
        const double period = double(g_bink->rateBottom) / g_bink->rateTop;
        const uint32 most = g_bink->frames < 120 ? g_bink->frames : 120;
        uint32 wrong = 0, late = 0, skipped = 0;
        double begin = Now(), worst = 0, longest = 0, start = 0;
        while (b[3] < most) {
            if (game.Call(Game::kWait, b)) {
                Sleep(1);
                continue;
            }
            int skip;
            do {
                uint32 frame = b[3];
                double from = Now();
                game.Call(Game::kDo, b);
                double end = Now();
                if (frame == 1)
                    start = end;
                else {
                    longest = end - from > longest ? end - from : longest;
                    double off = end - (start + (frame - 1) * period);
                    off = off < 0 ? -off : off;
                    worst = off > worst ? off : worst;
                    late += off > period;
                }
                wrong += !Same(buffers, frame - 1);
                game.Call<void>(Game::kNext, b);
                skip = game.Call(Game::kSkip, b);
                skipped += skip != 0;
            } while (skip);
        }
        double took = Now() - begin, due = (most - 1) * period;
        Print("  %u frames in %u ms, due %u ms; %u late, %u skipped; the farthest is %u ms off; the longest call %u us\r\n", most - 1,
              uint32(took * 1000), uint32(due * 1000), late, skipped, uint32(worst * 1000), uint32(longest * 1e6));
        Check(!wrong, "every picture is right");
        Check(took > due - 0.1 && took < due + 0.25, "it takes as long as it should");
        uint32 realtime[14];
        game.Call<void>(Game::kRealtime, b, realtime, 0u);
        Print("  read ahead: %u of %u\r\n", realtime[12], realtime[11]);
        Check(realtime[11] && realtime[12] * 10 > realtime[11] * 5, "it has read ahead");

        bool waits = true, goesOn = true;
        for (int round = 0; round < 20; round++) {
            game.Call(Game::kPause, b, 1);
            Sleep(round ? 30 : 400);
            waits = waits && game.Call(Game::kWait, b) == 1;
            game.Call(Game::kPause, b, 0);
            for (int i = 0; i < 200 && game.Call(Game::kWait, b); i++)
                Sleep(1);
            goesOn = goesOn && !game.Call(Game::kSkip, b);
            for (int i = 0; i < 1000; i++)
                goesOn = goesOn && !game.Call(Game::kWait, b);
        }
        Check(waits, "a pause waits");
        Check(goesOn, "and then goes on where it was, and what is due stays due");

        const uint32 there[] = {g_bink->frames / 2, g_bink->frames / 2 + 1, 5, 1, g_bink->frames};
        bool right = true;
        for (uint32 frame : there) {
            game.Call<void>(Game::kGoto, b, frame, 0u);
            game.Call(Game::kDo, b);
            right = right && b[3] == frame && Same(buffers, frame - 1);
        }
        Check(right, "jumps give the right pictures");
        game.Call<void>(Game::kLoop, b, 1);
        game.Call<void>(Game::kNext, b);
        game.Call(Game::kDo, b);
        Check(b[3] == 1 && Same(buffers, 0), "after the last comes the first");
        game.Call<void>(Game::kClose, b);
    }
    uint32* open[4];
    for (int i = 0; i < 200; i++) {  // closing at any moment
        for (auto& b : open)
            b = game.Call<uint32*>(Game::kOpen, static_cast<const void*>(g_file), 0x4004400u);
        if (i % 4)
            Sleep(i % 4);
        for (auto& b : open)
            game.Call<void>(Game::kClose, b);
    }
    Check(true, "800 videos opened and closed");
    Check(!game.Call<uint32*>(Game::kOpen, "missing.bik", 0x4400u), "a missing file isn't opened");
}

extern "C" void Main() {
    char *line = GetCommandLineA(), *arguments[3] = {};
    int count = 0;
    for (char* p = line; *p && count < 3;) {
        while (*p == ' ')
            p++;
        char stop = *p == '"' ? *p++ : ' ';
        if (*p)
            arguments[count++] = p;
        while (*p && *p != stop)
            p++;
        if (*p)
            *p++ = 0;
    }
    if (count < 2) {
        Print("no video given\r\n");
        ExitProcess(0);
    }
    uint32 most = 0;
    const bool play = arguments[2] && arguments[2][0] == 'p';
    for (const char* p = arguments[2]; p && *p; p++)
        most = most * 10 + (*p - '0');

    void* file = CreateFileA(arguments[1], 0x80000000, 1, nullptr, 3, 0, nullptr);
    uint32 size = GetFileSize(file, nullptr), got = 0;
    unsigned char* data = static_cast<unsigned char*>(VideoAlloc(uint64(size) + 16));
    static BinkFile bink;
    if (!ReadFile(file, data, size, &got, nullptr) || got != size || !bink.ReadHead(data) || !bink.ReadTable(data + BinkFile::kHead)) {
        Print("not a Bink file\r\n");
        ExitProcess(1);
    }
    Print("%c%c%c%c, %u x %u, %u frames, %u tracks\r\n", data[0], data[1], data[2], data[3], bink.width, bink.height, bink.frames, bink.tracks);

    if (play) {
        g_file = data;
        g_bink = &bink;
        if (!g_video.Start(bink.width, bink.height, (bink.flags & BinkFile::kAlpha) != 0) || !g_video2.Start(bink.width, bink.height))
            ExitProcess(1);
        Play(arguments[1]);
        Print("%u checks failed\r\n", g_bad);
        ExitProcess(g_bad != 0);
    }
    void* dll = LoadLibraryW(L".\\bink2w64.dll");
#define ORIGINAL(ret, name, ...) auto name = reinterpret_cast<ret (*)(__VA_ARGS__)>(GetProcAddress(dll, #name))
    ORIGINAL(void, BinkSetSoundTrack, uint32, const uint32*);
    ORIGINAL(void*, BinkOpen, const char*, uint32);
    ORIGINAL(void, BinkGetFrameBuffersInfo, void*, Buffers*);
    ORIGINAL(void, BinkRegisterFrameBuffers, void*, Buffers*);
    ORIGINAL(int, BinkDoFrame, void*);
    ORIGINAL(void, BinkNextFrame, void*);
    ORIGINAL(Track*, BinkOpenTrack, void*, uint32);
    ORIGINAL(uint32, BinkGetTrackData, Track*, void*);
    BinkSetSoundTrack(0, nullptr);
    void* theirs = BinkOpen(arguments[1], 0x4400 | (bink.flags & BinkFile::kAlpha));
    Buffers buffers = {};
    BinkGetFrameBuffersInfo(theirs, &buffers);
    Print("their buffers: %u of %u x %u, %u x %u\r\n", buffers.count, buffers.width, buffers.height, buffers.colorWidth, buffers.colorHeight);
    for (auto& picture : buffers.planes)
        for (int i = 0; i < 4; i++) {
            bool full = i == 0 || i == 3;
            picture[i].stride = full ? buffers.width : buffers.colorWidth;
            picture[i].pixels = static_cast<unsigned char*>(VideoAlloc(uint64(picture[i].stride) * ((full ? buffers.height : buffers.colorHeight) + 32)));
        }
    BinkRegisterFrameBuffers(theirs, &buffers);

    const bool second = bink.version != BinkFile::kBink1;
    if (second ? !g_video2.Start(bink.width, bink.height) : !g_video.Start(bink.width, bink.height, (bink.flags & BinkFile::kAlpha) != 0))
        ExitProcess(1);
    Track* tracks[BinkFile::kMostTracks];
    static Compare sound[BinkFile::kMostTracks];
    for (uint32 i = 0; i < bink.tracks; i++) {
        tracks[i] = BinkOpenTrack(theirs, i);
        bool ok = g_audio[i].Start(bink.track[i].rate, bink.track[i].flags);
        Print("track %u: %u Hz, %u bits, %u channels; ours: %s, %u channels\r\n", i, tracks[i]->rate, tracks[i]->bits, tracks[i]->channels,
              ok ? "yes" : "no", g_audio[i].Channels());
    }
    static short samples[1 << 20];

    uint32 bad = 0;
    long long spent[2] = {}, start, end, frequency;
    QueryPerformanceFrequency(&frequency);
    for (uint32 f = 0; f < bink.frames && (!most || f < most); f++) {
        QueryPerformanceCounter(&start);
        BinkDoFrame(theirs);
        QueryPerformanceCounter(&end);
        spent[0] += end - start;
        const unsigned char *packets[BinkFile::kMostTracks], *packet;
        uint32 sizes[BinkFile::kMostTracks], packetSize;
        if (!bink.Split(data + bink.FrameStart(f), bink.FrameSize(f), reinterpret_cast<const unsigned char*(&)[32]>(packets),
                        reinterpret_cast<unsigned int(&)[32]>(sizes), packet, reinterpret_cast<unsigned int&>(packetSize)))
            Print("frame %u: the packet doesn't add up\r\n", f), bad++;
        {
            QueryPerformanceCounter(&start);
            bool good = second ? g_video2.Decode(packet, packetSize, bink.IsKey(f)) : g_video.Decode(packet, packetSize);
            QueryPerformanceCounter(&end);
            spent[1] += end - start;
            for (int i = 0; i < (bink.flags & BinkFile::kAlpha ? 4 : 3); i++) {
                const VideoPlane& ours = second ? g_video2.Plane(i) : g_video.Plane(i);
                auto& plane = buffers.planes[buffers.shown][i];
                uint32 off = 0, x0 = 0, y0 = 0;
                for (int y = 0; y < ours.height; y++)
                    for (int x = 0; x < ours.width; x++)
                        if (ours.pixels[y * ours.stride + x] != plane.pixels[y * plane.stride + x] && !off++)
                            x0 = x, y0 = y;
                if ((off || !good) && bad++ < 12)
                    Print("frame %u, plane %u: %u pixels differ, the first at %u, %u%s\r\n", f, i, off, x0, y0, good ? "" : "; damaged");
            }
        }
        for (uint32 i = 0; i < bink.tracks; i++) {
            Compare& c = sound[i];
            c.theirs = samples;
            c.samples = BinkGetTrackData(tracks[i], samples) / 2;
            c.at = 0;
            g_channels = g_audio[i].Channels();
            g_audio[i].Decode(packets[i], sizes[i], Out, &c);
            if (c.at != c.samples && bad++ < 12)
                Print("frame %u, track %u: %u samples, theirs %u\r\n", f, i, c.at, c.samples);
        }
        BinkNextFrame(theirs);
    }
    for (uint32 i = 0; i < bink.tracks; i++) {
        Print("track %u: the farthest sample is %d off, %u differ\r\n", i, sound[i].worst, uint32(sound[i].different));
        bad += sound[i].worst > 1;
    }
    Print("their time %u ms, ours for the pictures %u ms\r\n", uint32(spent[0] * 1000 / frequency), uint32(spent[1] * 1000 / frequency));
    Print("%u differences\r\n", bad);
    ExitProcess(bad != 0);
}
