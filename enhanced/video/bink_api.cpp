// P0150: the functions of bink2w64.dll that the game calls. Videos that enhanced/video can play are played by it, the others
// go on to the original library. The game calls through its import table, so its entries there are what is replaced.
#include "code/core/file/ifilesystem.h"
#include "runtime/enhanced.h"
#include "video/bink_api.h"
#include "video/player.h"

extern "C" {
__declspec(dllimport) void* CreateFileA(const char*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) void* GetProcessHeap();
__declspec(dllimport) void* HeapAlloc(void*, unsigned long, uint64);
__declspec(dllimport) int HeapFree(void*, unsigned long, void*);
__declspec(dllimport) int VirtualProtect(void*, uint64, unsigned long, unsigned long*);
}
struct ReadAt {  // OVERLAPPED
    uint64 internal[2];
    unsigned long low, high;
    void* event;
};
extern "C" __declspec(dllimport) int ReadFile(void* file, void* to, unsigned long size, unsigned long* read, ReadAt* at);

void* VideoAlloc(uint64 size) { return HeapAlloc(GetProcessHeap(), 8, size); }
void VideoFree(void* memory) {
    if (memory)
        HeapFree(GetProcessHeap(), 0, memory);
}

// Where the file is: in memory, a file of Windows, or a place in one of the engine's files.
struct Source : VideoSource {
    const unsigned char* memory;
    void* file;
    int engineFile;
    uint64 base;

    bool Read(uint64 at, void* to, unsigned int size) override {
        if (memory) {
            memcpy(to, memory + at, size);
            return true;
        }
        if (file) {
            ReadAt where = {{}, (unsigned long)at, (unsigned long)(at >> 32), nullptr};
            unsigned long read = 0;
            return ReadFile(file, to, size, &read, &where) && read == size;
        }
        uint32 read = 0;
        return IFileSystem::GetInstance()->ReadFileAt(base + at, engineFile, to, size, &read) && read == size;
    }
    void Close() override {
        if (file)
            CloseHandle(file);
        file = nullptr;
    }
};

struct BinkBuffers {
    unsigned int count, width, height, colorWidth, colorHeight, shown;
    struct {
        unsigned int wanted;
        unsigned char* pixels;
        unsigned int stride;
    } planes[2][4];
};
static_assert(sizeof(BinkBuffers) == 0xD8, "BINKFRAMEBUFFERS");

// The game reads these of the library's BINK by itself.
struct BINK {
    unsigned int width, height, frames, frame, lastFrame, rateTop, rateBottom, readError, openFlags;
    unsigned int pad24[5], tracks, pad3C, soundOn, pad44[0x44], paused;
    unsigned int copied;  // the frame's picture has been given out
    BINK* next;
    BinkBuffers* buffers;
    Source source;
    VideoPlayer player;
};
FC4_OFFSET(BINK, frame, 0xC);
FC4_OFFSET(BINK, rateTop, 0x14);
FC4_OFFSET(BINK, tracks, 0x38);
FC4_OFFSET(BINK, soundOn, 0x40);
FC4_OFFSET(BINK, paused, 0x154);

enum OpenFlags : unsigned int { kOpenAlpha = 0x100000, kOpenHandle = 0x800000, kOpenMemory = 0x4000000 };

static BINK* g_ours;
static SRWLOCK g_lock;
static unsigned int g_trackIds[BinkFile::kMostTracks];
static int g_trackCount = 1;  // the library's default: track 0

static bool Ours(BINK* b) {
    Lock lock(g_lock);
    for (BINK* o = g_ours; o; o = o->next)
        if (o == b)
            return true;
    return false;
}

static struct Originals {
    BINK* (*open)(const void* name, unsigned int flags);
    void (*close)(BINK*);
    int (*doFrame)(BINK*);
    void (*nextFrame)(BINK*);
    void (*go)(BINK*, unsigned int, unsigned int);
    int (*wait)(BINK*);
    int (*shouldSkip)(BINK*);
    int (*pause)(BINK*, int);
    void (*setWillLoop)(BINK*, int);
    void (*setVolume)(BINK*, unsigned int, int);
    void (*setSoundTrack)(unsigned int, const unsigned int*);
    void (*getRealtime)(BINK*, unsigned int*, unsigned int);
    int (*controlBackgroundIO)(BINK*, unsigned int);
    void (*getFrameBuffersInfo)(BINK*, BinkBuffers*);
    void (*registerFrameBuffers)(BINK*, BinkBuffers*);
} g_original;

static void Forget(BINK* b) {
    {
        Lock lock(g_lock);
        for (BINK** o = &g_ours; *o; o = &(*o)->next)
            if (*o == b) {
                *o = b->next;
                break;
            }
    }
    b->player.Stop();
    VideoFree(b);
}

static BINK* OurOpen(const void* name, unsigned int flags) {
    BINK* b = (BINK*)VideoAlloc(sizeof(BINK));
    if (!b)
        return nullptr;
    new (b) BINK();
    if (flags & kOpenMemory)
        b->source.memory = (const unsigned char*)name;
    else if (flags & kOpenHandle) {
        b->source.engineFile = (int)(long long)name;
        b->source.base = IFileSystem::GetInstance()->SetFilePointer(b->source.engineFile, 0, IFileSystem::ESeekMoveMode_Cur);
    } else {
        b->source.file = CreateFileA((const char*)name, 0x80000000, 1, nullptr, 3, 0x08000000, nullptr);  // read in order
        if (b->source.file == (void*)~0ull)
            b->source.file = nullptr;
    }
    const bool there = flags & (kOpenMemory | kOpenHandle) || b->source.file;
    if (!there || !b->player.Start(&b->source, g_trackIds, g_trackCount)) {
        if (there)
            b->player.Stop();
        if (flags & kOpenHandle)
            IFileSystem::GetInstance()->SetFilePointer(b->source.engineFile, b->source.base, IFileSystem::ESeekMoveMode_Begin);
        VideoFree(b);
        return nullptr;
    }
    const BinkFile& file = b->player.File();
    b->width = file.width;
    b->height = file.height;
    b->frames = file.frames;
    b->frame = 1;
    b->rateTop = file.rateTop;
    b->rateBottom = file.rateBottom;
    b->openFlags = flags | file.flags;
    b->tracks = file.tracks;
    b->soundOn = b->player.HasSound();
    Lock lock(g_lock);
    b->next = g_ours;
    g_ours = b;
    return b;
}

static BINK* Open(const void* name, unsigned int flags) {
    BINK* b = OurOpen(name, flags);
    if (b) {
        EnhancedLog("video: ours plays one of this many frames", b->frames);
        return b;
    }
    EnhancedLog("video: the original library plays one");
    return g_original.open(name, flags);
}
static void Close(BINK* b) { Ours(b) ? Forget(b) : g_original.close(b); }

static void CopyPlane(void* user, int i, const VideoPlane& from) {
    const BinkBuffers& buffers = *(BinkBuffers*)user;
    auto& to = buffers.planes[buffers.count == 2 ? buffers.shown ^ 1 : 0][i];
    if (to.pixels)
        for (int y = 0; y < from.height; ++y)
            memcpy(to.pixels + (uint64)y * to.stride, from.pixels + (uint64)y * from.stride, from.width);
}
static int DoFrame(BINK* b) {
    if (!Ours(b))
        return g_original.doFrame(b);
    if (!b->buffers || b->copied)
        return 0;
    if (b->player.Show(CopyPlane, b->buffers) && b->buffers->count == 2)
        b->buffers->shown ^= 1;
    b->lastFrame = b->frame;
    b->copied = 1;
    return 0;
}
static void NextFrame(BINK* b) {
    if (!Ours(b))
        return g_original.nextFrame(b);
    b->player.Next();
    b->frame = b->player.Frame() + 1;
    b->copied = 0;
}
static void Goto(BINK* b, unsigned int frame, unsigned int flags) {
    if (!Ours(b))
        return g_original.go(b, frame, flags);
    frame = frame < 1 ? 1 : frame > b->frames ? b->frames : frame;
    if (flags & 1)  // only to the nearest frame that stands by itself
        while (frame > 1 && !b->player.File().IsKey(frame - 1))
            --frame;
    if (frame == b->frame)
        return;
    b->player.Go(frame - 1);
    b->frame = frame;
    b->copied = 0;
}

static int Wait(BINK* b) {
    if (!Ours(b))
        return g_original.wait(b);
    return b->paused || b->player.Due() > 0;
}
static int ShouldSkip(BINK* b) {
    if (!Ours(b))
        return g_original.shouldSkip(b);
    // when the frame after this one is due as well, and neither is the last
    return b->soundOn && !b->paused && b->frame + 2 < b->frames && b->player.Due() < -(double)b->rateBottom / b->rateTop;
}
static int Pause(BINK* b, int paused) {
    if (!Ours(b))
        return g_original.pause(b, paused);
    b->paused = paused;
    b->player.Pause(paused != 0);
    return paused;
}
static void SetWillLoop(BINK* b, int loops) {
    if (!Ours(b))
        return g_original.setWillLoop(b, loops);
    b->player.WillLoop(loops != 0);
}
static void SetVolume(BINK* b, unsigned int trackId, int volume) {
    if (!Ours(b))
        return g_original.setVolume(b, trackId, volume);
    b->player.SetVolume(trackId, (float)volume / 32768);
}
static void SetSoundTrack(unsigned int count, const unsigned int* ids) {  // for what is opened from now on
    g_trackCount = count < BinkFile::kMostTracks ? (int)count : (int)BinkFile::kMostTracks;
    for (int i = 0; i < g_trackCount; ++i)
        g_trackIds[i] = ids[i];
    g_original.setSoundTrack(count, ids);
}
static void GetRealtime(BINK* b, unsigned int* out, unsigned int frames) {
    if (!Ours(b))
        return g_original.getRealtime(b, out, frames);
    for (int i = 0; i < 14; ++i)
        out[i] = 0;
    out[0] = b->frame;
    out[1] = b->rateTop;
    out[2] = b->rateBottom;
    out[11] = 1000;  // the read-ahead's size, and what is in it: the only two the game looks at
    out[12] = (unsigned int)(b->player.Filled() * 1000);
}
static int ControlBackgroundIO(BINK* b, unsigned int flags) {
    if (!Ours(b))
        return g_original.controlBackgroundIO(b, flags);
    if (flags & 3)
        b->player.ReadAhead((flags & 2) != 0);
    return (int)(flags & 3);
}
static void GetFrameBuffersInfo(BINK* b, BinkBuffers* out) {
    if (!Ours(b))
        return g_original.getFrameBuffersInfo(b, out);
    *out = {};
    out->count = b->frames == 1 ? 1 : 2;
    out->width = b->player.Plane(kPlaneY).width;
    out->height = b->player.Plane(kPlaneY).height;
    out->colorWidth = b->player.Plane(kPlaneU).width;
    out->colorHeight = b->player.Plane(kPlaneU).height;
    for (unsigned int k = 0; k < out->count; ++k)
        for (int i = 0; i < 4; ++i)
            out->planes[k][i].wanted = i < 3 || b->openFlags & kOpenAlpha;
}
static void RegisterFrameBuffers(BINK* b, BinkBuffers* buffers) {
    if (!Ours(b))
        return g_original.registerFrameBuffers(b, buffers);
    b->buffers = buffers;
}

void InstallVideo(unsigned char* image) {
    static const struct {
        const char* name;
        const void* replacement;
        void* original;
    } kFunctions[] = {
#define BINK_FUNCTION(name, member) {"Bink" #name, (const void*)name, &g_original.member}
        BINK_FUNCTION(Open, open),
        BINK_FUNCTION(Close, close),
        BINK_FUNCTION(DoFrame, doFrame),
        BINK_FUNCTION(NextFrame, nextFrame),
        BINK_FUNCTION(Goto, go),
        BINK_FUNCTION(Wait, wait),
        BINK_FUNCTION(ShouldSkip, shouldSkip),
        BINK_FUNCTION(Pause, pause),
        BINK_FUNCTION(SetWillLoop, setWillLoop),
        BINK_FUNCTION(SetVolume, setVolume),
        BINK_FUNCTION(SetSoundTrack, setSoundTrack),
        BINK_FUNCTION(GetRealtime, getRealtime),
        BINK_FUNCTION(ControlBackgroundIO, controlBackgroundIO),
        BINK_FUNCTION(GetFrameBuffersInfo, getFrameBuffersInfo),
        BINK_FUNCTION(RegisterFrameBuffers, registerFrameBuffers),
    };
    const unsigned int imports = *(unsigned int*)(image + *(int*)(image + 0x3C) + 0x90);
    unsigned int found = 0;
    for (const unsigned int* dll = (unsigned int*)(image + imports); dll[3]; dll += 5) {
        if (_stricmp((const char*)image + dll[3], "bink2w64.dll"))
            continue;
        const uint64* name = (uint64*)(image + dll[0]);
        void** slot = (void**)(image + dll[4]);
        for (; *name; ++name, ++slot)
            for (const auto& f : kFunctions) {
                if ((long long)*name < 0 || strcmp((const char*)image + *name + 2, f.name))
                    continue;
                *(void**)f.original = *slot;
                unsigned long before;
                if (VirtualProtect(slot, 8, 4, &before)) {
                    *slot = (void*)f.replacement;
                    VirtualProtect(slot, 8, before, &before);
                    ++found;
                }
            }
    }
    EnhancedLog("P0150 functions of bink2w64.dll replaced:", found);
}
