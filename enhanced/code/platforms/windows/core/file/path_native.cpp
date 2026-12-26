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

FC4_WINAPI int MessageBoxW(void* window, const wchar_t* text, const wchar_t* title, uint32 type);

// P0133. 180078C30
// Both of the user's folders, Documents and AppData\Local, are <game>\Saved.
void CNomadPath::ResetWithPath_Native(const char*) {
    uint32 length = m_mainPath.Length();
    if (length && m_mainPath[length - 1] != '\\' && m_mainPath[length - 1] != '/')
        m_mainPath += "\\";
    m_dataPath = m_mainPath + "data_win32\\";
    SetGenericDataPath((m_mainPath + "data\\").m_container.CStr());
    m_outputPath = m_mainPath + "Output\\x86-x64\\";
    char saved[1024];
    if (!WideToUtf8((const unsigned short*)EnhancedFolder(), saved))
        EnhancedLog("files: the path of the folder Saved is too long");
    saved[strlen(saved) - 1] = 0;  // SetPersonalPathGameSuffix adds it again
    m_personalPathRoot = saved;
    m_personalApplicationDataPathRoot = saved;
    SetPersonalPathGameSuffix("");
    static bool isTold;
    if (!EnhancedCanSave() && !isTold) {
        isTold = true;
        MessageBoxW(nullptr,
                    L"Windows doesn't let the game write to its own folder, so nothing can be saved: no settings and no "
                    L"progress.\n\nMove the game to a folder of yours, outside of Program Files.",
                    L"Far Cry 4", 0x30 /* a warning */);
    }
}

// P0133. 180072440
// The game asks for "My Games\Far Cry 4\<player>\": in a folder of the game's own that is only <player>.
void CNomadPath::SetPersonalPathGameSuffix(const char* suffix) {
    static const char kShared[] = "My Games\\Far Cry 4\\";
    if (!strncmp(suffix, kShared, sizeof(kShared) - 1))
        suffix += sizeof(kShared) - 1;
    m_personalPath = m_personalPathRoot + "\\" + suffix;
    m_personalApplicationDataPath = m_personalApplicationDataPathRoot + "\\" + suffix;
}
