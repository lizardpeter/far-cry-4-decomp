// The little the renderer needs from the operating system. One implementation for the game (vk_platform_win32.cpp); the
// renderer's own tests bring theirs (tests/enhanced/vulkan/platform_host.cpp).
#pragma once

#include "vulkan/vk_api.h"
#ifdef _WIN32
#include "fc4.h"  // memcpy and the like
#else
#include <string.h>
#endif

void* GfxVkPlatform_OpenLoader();  // the Vulkan loader, or null
void* GfxVkPlatform_Symbol(void* library, const char* name);
void GfxVkPlatform_Log(const char* text);
void* GfxVkPlatform_Alloc(unsigned long long size);  // zeroed
void* GfxVkPlatform_Realloc(void* block, unsigned long long size);
void GfxVkPlatform_Free(void* block);
// A file next to the enhanced DLL. Reading gives null when it isn't there; the caller frees the contents.
void* GfxVkPlatform_ReadFile(const char* name, unsigned long long* size);
// Whole or not at all: under another name first, then it takes the old one's place.
void GfxVkPlatform_WriteFile(const char* name, const void* data, unsigned long long size);
unsigned int GfxVkPlatform_ThreadId();
unsigned int GfxVkPlatform_Processors();
// A thread for work that nobody waits for: it only gets time that the game's threads leave, until it is made urgent.
void* GfxVkPlatform_StartThread(void (*run)(void* argument), void* argument);
void GfxVkPlatform_SetUrgent(void* thread, bool urgent);
void GfxVkPlatform_JoinThread(void* thread);
void GfxVkPlatform_Yield();
void* GfxVkPlatform_CreateSemaphore();
void GfxVkPlatform_Signal(void* semaphore, unsigned int count);
bool GfxVkPlatform_Wait(void* semaphore, unsigned int milliseconds);  // whether it was signalled
void GfxVkPlatform_DestroySemaphore(void* semaphore);
unsigned long long GfxVkPlatform_Microseconds();
// The instance extension the window's surface needs, and the surface for a window (an HWND in the game).
const char* GfxVkPlatform_SurfaceExtension();
VkResult GfxVkPlatform_CreateSurface(VkInstance instance, void* window, VkSurfaceKHR* surface);
