#include "code/core/file/path.h"
#include "files/widepath.h"
#include "runtime/enhanced.h"

constexpr int EXE_PATH_SIZE = 260;  // what every caller has room for

// P0113 (B0194). 180069CE0
// In UTF-8, as the engine's other paths. The original goes through the C locale, which has no character above 255.
void CNomadPath::DetermineExePath(char* path) {
    unsigned short modulePath[1024];
    const unsigned short* alternate = ms_alternateModulePath.m_container.CStr();
    if (!*alternate) {
        unsigned short fileName[260];
        fileName[0] = modulePath[0] = 0;
        GetModuleFileNameW(GetModuleHandleW(nullptr), fileName, 260);
        PathCanonicalizeW(modulePath, fileName);
    } else {
        uint64 length = 0;
        for (; alternate[length] && length < 1023; length++)
            modulePath[length] = alternate[length];
        modulePath[length] = 0;
    }
    char(&out)[EXE_PATH_SIZE] = *(char(*)[EXE_PATH_SIZE])path;
    if (!WideToUtf8(modulePath, out)) {  // the short names have one byte for each character
        unsigned short shortPath[1024];
        uint32 length = GetShortPathNameW(modulePath, shortPath, 1024);
        if (!length || length >= 1024 || !WideToUtf8(shortPath, out))
            EnhancedLog("files: the game's own path is too long");
    }
    RemoveFileSpec(path);
}
