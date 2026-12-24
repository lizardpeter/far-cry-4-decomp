// The engine's paths are UTF-8, as its searches and the user's own folders give them. Windows' functions for char take
// them for the ANSI code page, so everything that opens, makes or removes a file goes through these.
#pragma once
#include "fc4_win32_file.h"

FC4_WINAPI int MultiByteToWideChar(uint32 codePage, uint32 flags, const char* from, int size, unsigned short* to, int room);
FC4_WINAPI int WideCharToMultiByte(uint32 codePage, uint32 flags, const unsigned short* from, int size, char* to, int room,
                                   const char* fallback, int* usedFallback);
FC4_WINAPI void* CreateFileW(const unsigned short* name, uint32 access, uint32 share, void* security, uint32 creation,
                             uint32 flags, void* templateFile);
FC4_WINAPI int CreateDirectoryW(const unsigned short* name, void* security);
FC4_WINAPI uint32 GetFileAttributesW(const unsigned short* name);
FC4_WINAPI int GetFileAttributesExW(const unsigned short* name, int level, WIN32_FILE_ATTRIBUTE_DATA* info);
FC4_WINAPI int SetFileAttributesW(const unsigned short* name, uint32 attributes);
FC4_WINAPI int CopyFileW(const unsigned short* from, const unsigned short* to, int failIfExists);
FC4_WINAPI int MoveFileW(const unsigned short* from, const unsigned short* to);
FC4_WINAPI uint32 GetShortPathNameW(const unsigned short* path, unsigned short* out, uint32 room);
FC4_WINAPI uint32 GetPrivateProfileStringW(const unsigned short* section, const unsigned short* key,
                                           const unsigned short* defaultValue, unsigned short* out, uint32 size,
                                           const unsigned short* file);

constexpr uint32 kAnsi = 0, kUtf8 = 65001;  // CP_ACP, CP_UTF8
constexpr uint32 kErrInvalidChars = 8;      // MB_ERR_INVALID_CHARS
constexpr uint32 kNoBestFitChars = 0x400;   // WC_NO_BEST_FIT_CHARS

// A path for Windows' W functions. What isn't UTF-8 came from an ANSI function (the command line) and is read as that. A
// path that is too long becomes an empty one, which every function refuses.
class WidePath {
public:
    explicit WidePath(const char* path) {
        if (!MultiByteToWideChar(kUtf8, kErrInvalidChars, path, -1, m_path, kRoom)
            && !MultiByteToWideChar(kAnsi, 0, path, -1, m_path, kRoom))
            m_path[0] = 0;
    }
    operator const unsigned short*() const { return m_path; }
    unsigned short* Get() { return m_path; }

private:
    static constexpr int kRoom = 1024;
    unsigned short m_path[kRoom];
};

// False, and an empty text, if it doesn't fit.
template <int N> __forceinline bool WideToUtf8(const unsigned short* from, char (&to)[N]) {
    if (WideCharToMultiByte(kUtf8, 0, from, -1, to, N, nullptr, nullptr))
        return true;
    to[0] = 0;
    return false;
}
