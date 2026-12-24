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
void GfxVkPlatform_WriteFile(const char* name, const void* data, unsigned long long size);
unsigned int GfxVkPlatform_ThreadId();
// The instance extension the window's surface needs, and the surface for a window (an HWND in the game).
const char* GfxVkPlatform_SurfaceExtension();
VkResult GfxVkPlatform_CreateSurface(VkInstance instance, void* window, VkSurfaceKHR* surface);
