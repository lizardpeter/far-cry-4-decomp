// fc4_enhanced as the game's XINPUT9_1_0.dll: forwards the four XInput functions to the system's DLL, and replaces the
// functions of FC64.dll that enhanced/ redefines.
//
// FC64.dll imports XINPUT9_1_0.dll and Windows looks in the exe's folder first, so DllMain here runs after FC64.dll is
// mapped and relocated and before any of its code. Files on disk stay as they are. An FC64.dll that this build wasn't
// made for is left alone, and then only the forwarding remains.
#include "enhanced.h"
#include "settings.h"
#include "simd/cpu.h"
#include "video/bink_api.h"

using HANDLE = void*;
#define WINAPI_IMPORT extern "C" __declspec(dllimport)
WINAPI_IMPORT void* GetModuleHandleW(const wchar_t*);
WINAPI_IMPORT unsigned long GetModuleFileNameW(void*, wchar_t*, unsigned long);
WINAPI_IMPORT unsigned int GetSystemDirectoryW(wchar_t*, unsigned int);
WINAPI_IMPORT void* LoadLibraryW(const wchar_t*);
WINAPI_IMPORT void* GetProcAddress(void*, const char*);
WINAPI_IMPORT HANDLE CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long, HANDLE);
WINAPI_IMPORT int CreateDirectoryW(const wchar_t*, void*);
WINAPI_IMPORT int MoveFileExW(const wchar_t*, const wchar_t*, unsigned long);
WINAPI_IMPORT int WriteFile(HANDLE, const void*, unsigned long, unsigned long*, void*);
WINAPI_IMPORT unsigned int GetPrivateProfileIntW(const wchar_t*, const wchar_t*, int, const wchar_t*);
WINAPI_IMPORT void* VirtualAlloc(void*, uint64, unsigned long, unsigned long);
WINAPI_IMPORT int VirtualProtect(void*, uint64, unsigned long, unsigned long*);
WINAPI_IMPORT int FlushInstructionCache(HANDLE, const void*, uint64);
WINAPI_IMPORT HANDLE GetCurrentProcess();
WINAPI_IMPORT int DisableThreadLibraryCalls(void*);

// One replaced function; the table is written by tools/build_enhanced.py. RVAs are FC64.dll's.
struct Redirect {
    unsigned int rva;
    unsigned int stolen;           // whole instructions the jump overwrites, if they can be moved, else 0
    unsigned char expected[16];    // the original's first bytes
    const void* replacement;
    const void** original;         // receives a callable original, or null
    const wchar_t* patch;          // its id in records/patches.tsv
    const char* name;
    unsigned int renderer;         // the renderer (settings.h) it is for, ~0 for any
};
// A function of src/ that the original keeps (tools/live_src.py): calls of ours go to the original's.
struct Forward {
    unsigned char* ours;
    uint64 rva;
};
extern "C" {
extern const Forward fc4_forwards[];
extern const unsigned int fc4_forward_count;
extern const Redirect fc4_redirects[];
extern const unsigned int fc4_redirect_count, fc4_timestamp, fc4_image_size;
extern const uint64 fc4_preferred_base;
extern uint64 fc4_slots_start[], fc4_slots_end[];
}

static wchar_t g_folder[1040];
static wchar_t g_ini[1100];
static HANDLE g_log;
static unsigned int* g_counts;
static unsigned int g_patched;

static void Join(wchar_t* out, const wchar_t* folder, const wchar_t* file) {
    while ((*out = *folder++))
        ++out;
    while ((*out++ = *file++)) {
    }
}

bool EnhancedPatchOn(const wchar_t* patch) {
    return GetPrivateProfileIntW(L"patches", patch, 1, g_ini) != 0;
}

// Everything the game keeps is in one folder of its own: <game>\Saved, where <game>\bin has the DLLs. (If they aren't in
// a folder "bin", Saved is next to them.)
static const wchar_t kSaved[] = L"Saved\\";

static wchar_t* ModuleFolder(wchar_t* out) {
    wchar_t* end = out + GetModuleFileNameW(GetModuleHandleW(L"FC64.dll"), out, 1000);
    while (end > out && end[-1] != L'\\')
        --end;
    *end = 0;
    return end;
}

const wchar_t* EnhancedFolder() {
    if (!g_folder[0]) {
        wchar_t* end = ModuleFolder(g_folder);
        if (end - g_folder > 5 && end[-5] == L'\\' && (end[-4] | 32) == L'b' && (end[-3] | 32) == L'i' && (end[-2] | 32) == L'n')
            end -= 4;
        for (const wchar_t* from = kSaved; (*end++ = *from++);) {
        }
    }
    return g_folder;
}

bool EnhancedCanSave() { return g_log != (HANDLE)~0ull; }

// Makes the folder, and moves in what earlier versions left next to the DLLs. What is in the folder already stays.
static void PrepareFolder() {
    CreateDirectoryW(EnhancedFolder(), nullptr);
    static wchar_t old[1040], from[1100], to[1100];
    ModuleFolder(old);
    static const wchar_t* const kFiles[] = {L"fc4_enhanced.ini", L"fc4_enhanced.log", L"fc4_online.ini",
                                            L"fc4_vulkan_pipelines.bin", L"fc4_vulkan_draws.bin"};
    for (const wchar_t* file : kFiles) {
        Join(from, old, file);
        Join(to, g_folder, file);
        MoveFileExW(from, to, 0);
    }
}

void EnhancedLog(const char* text) {
    if (!g_log || g_log == (HANDLE)~0ull)
        return;
    unsigned long length = 0, written;
    while (text[length])
        ++length;
    WriteFile(g_log, text, length, &written, nullptr);
    WriteFile(g_log, "\r\n", 2, &written, nullptr);
}

static char* Hex(char* out, uint64 value) {
    char digits[16];
    int n = 0;
    do
        digits[n++] = "0123456789ABCDEF"[value & 15];
    while (value >>= 4);
    while (n)
        *out++ = digits[--n];
    *out = 0;
    return out;
}

void EnhancedLog(const char* text, uint64 hex) {
    char line[512];
    int n = 0;
    while (text[n] && n < 480) {
        line[n] = text[n];
        ++n;
    }
    line[n++] = ' ';
    Hex(line + n, hex);
    EnhancedLog(line);
}

static unsigned char* AllocateNear(unsigned char* image, uint64 imageSize, uint64 size) {
    // A 5-byte jump reaches 2 GB: look for free space just above the image, then below.
    for (uint64 step = 0x10000; step < 0x70000000; step += 0x10000) {
        if (void* p = VirtualAlloc((void*)(((uint64)image + imageSize + step) & ~0xFFFFull), size, 0x3000, 0x04))
            return (unsigned char*)p;
        if (step + size < (uint64)image)
            if (void* p = VirtualAlloc((void*)(((uint64)image - size - step) & ~0xFFFFull), size, 0x3000, 0x04))
                return (unsigned char*)p;
    }
    return nullptr;
}

static unsigned char* EmitJump(unsigned char* p, const void* target) {  // jmp [rip]; address
    static const unsigned char jump[6] = {0xFF, 0x25, 0, 0, 0, 0};
    for (int i = 0; i < 6; ++i)
        *p++ = jump[i];
    *(const void* __unaligned*)p = target;
    return p + 8;
}

static bool Matches(unsigned char* image) {
    if (image[0] != 'M' || image[1] != 'Z') {
        EnhancedLog("FC64.dll has no PE header; nothing replaced");
        return false;
    }
    const unsigned char* pe = image + *(int*)(image + 0x3C);
    unsigned int timestamp = *(unsigned int*)(pe + 8), size = *(unsigned int*)(pe + 0x50);
    if (timestamp != fc4_timestamp || size != fc4_image_size) {
        EnhancedLog("this FC64.dll isn't the one this build is for; nothing replaced. Its time stamp:", timestamp);
        EnhancedLog("its image size:", size);
        return false;
    }
    for (unsigned int i = 0; i < fc4_redirect_count; ++i)
        for (int k = 0; k < 16; ++k)
            if (image[fc4_redirects[i].rva + k] != fc4_redirects[i].expected[k]) {
                EnhancedLog(fc4_redirects[i].name);
                EnhancedLog("has been changed by something else; nothing replaced. RVA:", fc4_redirects[i].rva);
                return false;
            }

    return true;
}

static void Install(unsigned char* image) {
    uint64 delta = (uint64)image - fc4_preferred_base;
    for (uint64* slot = fc4_slots_start; slot != fc4_slots_end; ++slot)
        *slot += delta;

    for (unsigned int i = 0; i < fc4_forward_count; ++i) {  // functions start 16 bytes apart, so the jump fits
        unsigned long before;
        VirtualProtect(fc4_forwards[i].ours, 14, 0x40, &before);
        EmitJump(fc4_forwards[i].ours, image + fc4_forwards[i].rva);
        VirtualProtect(fc4_forwards[i].ours, 14, before, &before);
        FlushInstructionCache(GetCurrentProcess(), fc4_forwards[i].ours, 14);
    }

    // Per function: jump to the replacement (with a counter in front if asked for), then the moved original start.
    const unsigned int stride = 64;
    uint64 islandSize = (uint64)fc4_redirect_count * stride + 0x1000;
    unsigned char* island = AllocateNear(image, fc4_image_size, islandSize);
    if (!island)
        return EnhancedLog("no free memory near FC64.dll; nothing replaced");
    bool count = GetPrivateProfileIntW(L"enhanced", L"count_calls", 0, g_ini) != 0;
    if (count)
        g_counts = (unsigned int*)VirtualAlloc(nullptr, fc4_redirect_count * 4ull + 4, 0x3000, 0x04);

    for (unsigned int i = 0; i < fc4_redirect_count; ++i) {
        const Redirect& r = fc4_redirects[i];
        unsigned char* p = island + (uint64)i * stride;
        if (g_counts) {  // push rax; mov rax, counter; lock inc dword [rax]; pop rax
            *p++ = 0x50, *p++ = 0x48, *p++ = 0xB8;
            *(void* __unaligned*)p = &g_counts[i];
            p += 8;
            *p++ = 0xF0, *p++ = 0xFF, *p++ = 0x00, *p++ = 0x58;
        }
        p = EmitJump(p, r.replacement);
        if (r.original) {
            *r.original = p;
            for (unsigned int k = 0; k < r.stolen; ++k)
                *p++ = image[r.rva + k];
            EmitJump(p, image + r.rva + r.stolen);
        }
    }
    unsigned long old;
    VirtualProtect(island, islandSize, 0x20, &old);

    for (unsigned int i = 0; i < fc4_redirect_count; ++i) {
        const Redirect& r = fc4_redirects[i];
        if (r.renderer != ~0u && r.renderer != (unsigned int)g_settings.renderer)
            continue;
        if (!EnhancedPatchOn(r.patch)) {
            EnhancedLog("switched off in fc4_enhanced.ini:");
            EnhancedLog(r.name);
            continue;
        }
        unsigned char* at = image + r.rva;
        if (!VirtualProtect(at, 5, 0x40, &old)) {
            EnhancedLog("could not write to RVA", r.rva);
            continue;
        }
        at[0] = 0xE9;
        *(int __unaligned*)(at + 1) = (int)(island + (uint64)i * stride - (at + 5));
        VirtualProtect(at, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, 5);
        ++g_patched;
        EnhancedLog(r.name);
    }
    if (EnhancedPatchOn(L"P0150"))
        InstallVideo(image);
    EnhancedLog("FC64.dll at", (uint64)image);
    EnhancedLog("functions replaced:", g_patched);
}

static void* SystemXInput(const char* name) {
    static void* module;
    if (!module) {
        // By full path: a bare name would find this DLL again.
        wchar_t folder[512], path[600];
        GetSystemDirectoryW(folder, 512);
        Join(path, folder, L"\\XINPUT9_1_0.dll");
        module = LoadLibraryW(path);
        if (!module) {
            Join(path, folder, L"\\XINPUT1_4.dll");
            module = LoadLibraryW(path);
        }
    }
    return module ? GetProcAddress(module, name) : nullptr;
}

#define FORWARD(name, params, args)                                      \
    extern "C" __declspec(dllexport) unsigned long name params {         \
        using Function = unsigned long params;                           \
        static Function* function;                                       \
        if (!function)                                                   \
            function = (Function*)SystemXInput(#name);                   \
        return function ? function args : 1167; /* not connected */     \
    }
FORWARD(XInputGetState, (unsigned long user, void* state), (user, state))
FORWARD(XInputSetState, (unsigned long user, void* vibration), (user, vibration))
FORWARD(XInputGetCapabilities, (unsigned long user, unsigned long flags, void* caps), (user, flags, caps))
FORWARD(XInputGetDSoundAudioDeviceGuids, (unsigned long user, void* render, void* capture), (user, render, capture))

extern "C" int DllMain(void* self, unsigned long reason, void*) {
    if (reason == 1) {
        DisableThreadLibraryCalls(self);
        unsigned char* image = (unsigned char*)GetModuleHandleW(L"FC64.dll");
        if (!image)
            return 1;  // another program: only forward
        PrepareFolder();
        wchar_t path[1100];
        Join(path, g_folder, L"fc4_enhanced.log");
        g_log = CreateFileW(path, 0x40000000, 1, nullptr, 2, 0x80, nullptr);
        Join(g_ini, g_folder, L"fc4_enhanced.ini");
        LoadEnhancedSettings(g_ini);
        if (!GetPrivateProfileIntW(L"enhanced", L"enabled", 1, g_ini)) {
            EnhancedLog("switched off in fc4_enhanced.ini");
            return 1;
        }
        if (!Matches(image))
            return 1;
        // The emulator calls replacements directly. Never install its test DLL.
        if (!Simd::wide || !Simd::HasAVX2()) {
            EnhancedLog("Enhanced requires AVX2 and OS support for YMM registers. Set [enhanced] enabled=0 to disable.");
            return 0;
        }
        Install(image);
    } else if (reason == 0 && g_counts) {
        for (unsigned int i = 0; i < fc4_redirect_count; ++i)
            EnhancedLog(fc4_redirects[i].name, g_counts[i]);
    }
    return 1;
}
