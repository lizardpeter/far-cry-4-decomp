// The Vulkan renderer's operating-system side for its own tests on Linux (enhanced/vulkan/vk_platform.h): the system's
// loader, and a headless surface where a test wants a swap chain without a window.
#include "vulkan/vk_platform.h"

#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

void* GfxVkPlatform_OpenLoader() {
    return dlopen("libvulkan.so.1", RTLD_NOW);
}

void* GfxVkPlatform_Symbol(void* library, const char* name) {
    return dlsym(library, name);
}

void GfxVkPlatform_Log(const char* text) {
    fprintf(stderr, "vulkan: %s\n", text);
}

void* GfxVkPlatform_Alloc(unsigned long long size) {
    return calloc(1, size);
}

void* GfxVkPlatform_Realloc(void* block, unsigned long long size) {
    return realloc(block, size);
}

void GfxVkPlatform_Free(void* block) {
    free(block);
}

unsigned int GfxVkPlatform_ThreadId() {
    return (unsigned int)gettid();
}

unsigned int GfxVkPlatform_Processors() {
    return (unsigned int)sysconf(_SC_NPROCESSORS_ONLN);
}

struct Thread {
    pthread_t thread;
    void (*run)(void*);
    void* argument;
};

void* GfxVkPlatform_StartThread(void (*run)(void* argument), void* argument) {
    Thread* thread = new Thread{{}, run, argument};
    const auto start = [](void* of) -> void* {
        ((Thread*)of)->run(((Thread*)of)->argument);
        return nullptr;
    };
    if (!pthread_create(&thread->thread, nullptr, start, thread))
        return thread;
    delete thread;
    return nullptr;
}

void GfxVkPlatform_SetUrgent(void*, bool) {}

void GfxVkPlatform_JoinThread(void* thread) {
    pthread_join(((Thread*)thread)->thread, nullptr);
    delete (Thread*)thread;
}

void GfxVkPlatform_Yield() {
    sched_yield();
}

void* GfxVkPlatform_CreateSemaphore() {
    sem_t* semaphore = new sem_t;
    sem_init(semaphore, 0, 0);
    return semaphore;
}

void GfxVkPlatform_Signal(void* semaphore, unsigned int count) {
    while (count--)
        sem_post((sem_t*)semaphore);
}

bool GfxVkPlatform_Wait(void* semaphore, unsigned int milliseconds) {
    timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_nsec += milliseconds % 1000 * 1000000l;
    until.tv_sec += milliseconds / 1000 + until.tv_nsec / 1000000000;
    until.tv_nsec %= 1000000000;
    return !sem_timedwait((sem_t*)semaphore, &until);
}

void GfxVkPlatform_DestroySemaphore(void* semaphore) {
    sem_destroy((sem_t*)semaphore);
    delete (sem_t*)semaphore;
}

unsigned long long GfxVkPlatform_Microseconds() {
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec * 1000000ull + now.tv_nsec / 1000;
}

const char* GfxVkPlatform_SurfaceExtension() {
    return "VK_EXT_headless_surface";
}

VkResult GfxVkPlatform_CreateSurface(VkInstance instance, void*, VkSurfaceKHR* surface) {
    PFN_vkCreateHeadlessSurfaceEXT create =
        (PFN_vkCreateHeadlessSurfaceEXT)vk.GetInstanceProcAddr(instance, "vkCreateHeadlessSurfaceEXT");
    if (!create)
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkHeadlessSurfaceCreateInfoEXT info = {VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
    return create(instance, &info, nullptr, surface);
}

static const char* PathOf(const char* name) {  // FC4_VULKAN_FILES, or nowhere
    static char path[1024];
    const char* folder = getenv("FC4_VULKAN_FILES");
    snprintf(path, sizeof(path), "%s/%s", folder ? folder : "/nonexistent", name);
    return path;
}

void* GfxVkPlatform_ReadFile(const char* name, unsigned long long* size) {
    FILE* in = fopen(PathOf(name), "rb");
    if (!in)
        return nullptr;
    fseek(in, 0, SEEK_END);
    *size = ftell(in);
    rewind(in);
    void* data = malloc(*size);
    if (fread(data, 1, *size, in) != *size) {
        free(data);
        data = nullptr;
    }
    fclose(in);
    return data;
}

void GfxVkPlatform_WriteFile(const char* name, const void* data, unsigned long long size) {
    FILE* out = fopen(PathOf(name), "wb");
    if (!out)
        return;
    fwrite(data, 1, size, out);
    fclose(out);
}
