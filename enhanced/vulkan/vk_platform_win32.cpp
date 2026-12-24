// The renderer's operating-system side in the game: Win32. vulkan-1.dll is the loader the GPU driver installs; it is
// opened by name, nothing is added to or changed in the system.
#include "runtime/enhanced.h"
#include "vulkan/vk_platform.h"

#define WINAPI_IMPORT extern "C" __declspec(dllimport)
WINAPI_IMPORT void* GetProcessHeap();
WINAPI_IMPORT void* HeapAlloc(void* heap, unsigned long flags, uint64 size);
WINAPI_IMPORT void* HeapReAlloc(void* heap, unsigned long flags, void* block, uint64 size);
WINAPI_IMPORT int HeapFree(void* heap, unsigned long flags, void* block);
WINAPI_IMPORT void* LoadLibraryW(const wchar_t* name);
WINAPI_IMPORT void* GetProcAddress(void* library, const char* name);
WINAPI_IMPORT void* GetModuleHandleW(const wchar_t* name);
WINAPI_IMPORT unsigned long GetCurrentThreadId();
WINAPI_IMPORT void* CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long,
                                void*);
WINAPI_IMPORT int ReadFile(void*, void*, unsigned long, unsigned long*, void*);
WINAPI_IMPORT int WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
WINAPI_IMPORT unsigned long GetFileSize(void*, unsigned long*);
WINAPI_IMPORT int CloseHandle(void*);
WINAPI_IMPORT int MoveFileExW(const wchar_t* from, const wchar_t* to, unsigned long flags);
WINAPI_IMPORT unsigned long GetActiveProcessorCount(unsigned short group);
WINAPI_IMPORT void* CreateThread(void* security, uint64 stackSize, unsigned long (*run)(void*), void* argument,
                                 unsigned long flags, unsigned long* id);
WINAPI_IMPORT int SetThreadPriority(void* thread, int priority);
WINAPI_IMPORT int SwitchToThread();
WINAPI_IMPORT void* CreateSemaphoreW(void* security, long initial, long most, const wchar_t* name);
WINAPI_IMPORT int ReleaseSemaphore(void* semaphore, long count, long* before);
WINAPI_IMPORT unsigned long WaitForSingleObject(void* handle, unsigned long milliseconds);
WINAPI_IMPORT int QueryPerformanceCounter(long long* ticks);
WINAPI_IMPORT int QueryPerformanceFrequency(long long* ticksPerSecond);

constexpr unsigned long kHeapZeroMemory = 8;

void* GfxVkPlatform_OpenLoader() {
    return LoadLibraryW(L"vulkan-1.dll");
}

void* GfxVkPlatform_Symbol(void* library, const char* name) {
    return GetProcAddress(library, name);
}

void GfxVkPlatform_Log(const char* text) {
    EnhancedLog(text);
}

void* GfxVkPlatform_Alloc(unsigned long long size) {
    return HeapAlloc(GetProcessHeap(), kHeapZeroMemory, size);
}

void* GfxVkPlatform_Realloc(void* block, unsigned long long size) {
    return block ? HeapReAlloc(GetProcessHeap(), 0, block, size) : HeapAlloc(GetProcessHeap(), 0, size);
}

void GfxVkPlatform_Free(void* block) {
    if (block)
        HeapFree(GetProcessHeap(), 0, block);
}

struct Path {
    wchar_t text[1200];
    explicit Path(const char* name, const char* suffix = "") {
        wchar_t *end = text, *last = text + 1199;
        for (const wchar_t* from = EnhancedFolder(); *from && end < last; ++from)
            *end++ = *from;
        const char* parts[] = {name, suffix};
        for (const char* part : parts)
            while (*part && end < last)
                *end++ = (unsigned char)*part++;
        *end = 0;
    }
};

static void* Open(const Path& path, bool write) {
    // GENERIC_WRITE, CREATE_ALWAYS; or GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING
    void* file =
        CreateFileW(path.text, write ? 0x40000000 : 0x80000000, write ? 0 : 1, nullptr, write ? 2 : 3, 0x80, nullptr);
    return file == (void*)~0ull ? nullptr : file;
}

void* GfxVkPlatform_ReadFile(const char* name, unsigned long long* size) {
    void* file = Open(Path(name), false);
    if (!file)
        return nullptr;
    unsigned long read = 0;
    const unsigned long length = GetFileSize(file, nullptr);
    void* data = length == ~0ul ? nullptr : GfxVkPlatform_Alloc(length + 1ull);
    if (data && (!ReadFile(file, data, length, &read, nullptr) || read != length)) {
        GfxVkPlatform_Free(data);
        data = nullptr;
    }
    CloseHandle(file);
    *size = length;
    return data;
}

void GfxVkPlatform_WriteFile(const char* name, const void* data, unsigned long long size) {
    const Path unfinished(name, ".new");
    void* file = Open(unfinished, true);
    if (!file)
        return;
    unsigned long written = 0;
    const bool isWhole = WriteFile(file, data, (unsigned long)size, &written, nullptr) && written == size;
    CloseHandle(file);
    if (isWhole)
        MoveFileExW(unfinished.text, Path(name).text, 1 /* MOVEFILE_REPLACE_EXISTING */);
}

unsigned int GfxVkPlatform_ThreadId() {
    return GetCurrentThreadId();
}

unsigned int GfxVkPlatform_Processors() {
    return GetActiveProcessorCount(0xFFFF /* ALL_PROCESSOR_GROUPS */);
}

struct ThreadStart {
    void (*run)(void*);
    void* argument;
};

static unsigned long RunThread(void* parameter) {
    const ThreadStart start = *(ThreadStart*)parameter;
    GfxVkPlatform_Free(parameter);
    start.run(start.argument);
    return 0;
}

void* GfxVkPlatform_StartThread(void (*run)(void* argument), void* argument) {
    ThreadStart* start = (ThreadStart*)GfxVkPlatform_Alloc(sizeof(ThreadStart));
    if (!start)
        return nullptr;
    *start = {run, argument};
    void* thread = CreateThread(nullptr, 0, RunThread, start, 0, nullptr);
    if (thread)
        GfxVkPlatform_SetUrgent(thread, false);
    else
        GfxVkPlatform_Free(start);
    return thread;
}

void GfxVkPlatform_SetUrgent(void* thread, bool urgent) {
    SetThreadPriority(thread, urgent ? 1 : -2);  // THREAD_PRIORITY_ABOVE_NORMAL, _LOWEST
}

void GfxVkPlatform_JoinThread(void* thread) {
    WaitForSingleObject(thread, ~0ul);
    CloseHandle(thread);
}

void GfxVkPlatform_Yield() {
    SwitchToThread();
}

void* GfxVkPlatform_CreateSemaphore() {
    return CreateSemaphoreW(nullptr, 0, 0x7FFFFFFF, nullptr);
}

void GfxVkPlatform_Signal(void* semaphore, unsigned int count) {
    ReleaseSemaphore(semaphore, (long)count, nullptr);
}

bool GfxVkPlatform_Wait(void* semaphore, unsigned int milliseconds) {
    return WaitForSingleObject(semaphore, milliseconds) == 0;
}

void GfxVkPlatform_DestroySemaphore(void* semaphore) {
    CloseHandle(semaphore);
}

unsigned long long GfxVkPlatform_Microseconds() {
    static long long frequency;
    long long ticks;
    if (!frequency)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&ticks);
    return (unsigned long long)((double)ticks * 1e6 / (double)frequency);
}

const char* GfxVkPlatform_SurfaceExtension() {
    return "VK_KHR_win32_surface";
}

// VK_KHR_win32_surface, declared here instead of through vulkan_win32.h (which wants the Windows SDK's types).
struct GfxVkWin32SurfaceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    void* hinstance;
    void* hwnd;
};
typedef VkResult(VKAPI_PTR* GfxVkCreateWin32Surface)(VkInstance, const GfxVkWin32SurfaceCreateInfo*,
                                                     const VkAllocationCallbacks*, VkSurfaceKHR*);

VkResult GfxVkPlatform_CreateSurface(VkInstance instance, void* window, VkSurfaceKHR* surface) {
    GfxVkCreateWin32Surface create =
        (GfxVkCreateWin32Surface)vk.GetInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR");
    if (!create)
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    GfxVkWin32SurfaceCreateInfo info;
    info.sType = (VkStructureType)1000009000;  // VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR
    info.pNext = nullptr;
    info.flags = 0;
    info.hinstance = GetModuleHandleW(nullptr);
    info.hwnd = window;
    return create(instance, &info, nullptr, surface);
}
