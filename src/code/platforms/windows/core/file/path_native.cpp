// The path is ours: the PC prototype doesn't say where its version was. Lines are those of the Xbox 360's,
// code/platforms/xenon/core/file/path_native.cpp.
#include "code/core/containers/stringutils.h"
#include "code/core/file/path.h"
#include "fc4_win32_file.h"

FC4_CRT uint64 wcstombs(char* to, const unsigned short* from, uint64 size);
FC4_CRT int wctomb(char* to, unsigned short c);
FC4_CRT int ___mb_cur_max_func();

// 1800766A0  path_native.cpp:6
CNomadPath::CNomadPath() {
    char path[260];
    DetermineExePath(path);
    m_exePath = path;
    m_exePath += "\\";
    ComputeMainPathFromExePath(m_exePath, m_mainPath);
    ResetWithPath(m_mainPath.m_container.CStr());
}

// 180078C30  path_native.cpp:15
void CNomadPath::ResetWithPath_Native(const char*) {
    uint32 length = m_mainPath.Length();
    if (length && m_mainPath[length - 1] != '\\' && m_mainPath[length - 1] != '/')
        m_mainPath += "\\";
    m_dataPath = m_mainPath + "data_win32\\";
    SetGenericDataPath((m_mainPath + "data\\").m_container.CStr());
    m_outputPath = m_mainPath + "Output\\x86-x64\\";
    unsigned short path[260];
    SHGetFolderPathW(nullptr, kCsidlPersonal, nullptr, 0, path);
    m_personalPathRoot = ndStringUtils::Wide2Char(path);
    unsigned short appDataPath[260];
    SHGetFolderPathW(nullptr, kCsidlLocalAppData, nullptr, 0, appDataPath);
    m_personalApplicationDataPathRoot = ndStringUtils::Wide2Char(appDataPath);
    SetPersonalPathGameSuffix("");
}

// 180069CE0  path_native.cpp:35
void CNomadPath::DetermineExePath(char* path) {
    unsigned short modulePath[260];
    unsigned short fileName[260];
    if (ms_alternateModulePath.m_container == (const unsigned short*)L"") {
        GetModuleFileNameW(GetModuleHandleW(nullptr), fileName, 260);
        PathCanonicalizeW(modulePath, fileName);
    } else {
        const unsigned short* from = ms_alternateModulePath.m_container.CStr();
        unsigned short* to = modulePath;
        while ((*to++ = *from++)) {
        }
    }
    uint64 length = 0;
    while (modulePath[length])
        length++;
    if (wcstombs(path, modulePath, (length + 1) * 2) == ~0ull) {
        // Some character has no form in the locale: all but those.
        path[0] = 0;
        for (uint64 i = 0; i < length; i++) {
            char character[2048];
            int size = wctomb(character, modulePath[i]);
            if (size > 0 && (uint32)size <= (uint32)___mb_cur_max_func()) {
                character[size] = 0;
                strcat(path, character);
            }
        }
    }
    RemoveFileSpec(path);
}

// 18001BD20
bool CNomadPath::RemoveFileSpec(char* path) {
    if (!path)
        return false;
    char* end = path + strlen(path) - 1;
    for (char* p = end; p > path; p--) {
        if (*p == '/' || *p == '\\') {
            if (p != end)
                p[1] = 0;
            return true;
        }
    }
    return false;
}

// 180072440
void CNomadPath::SetPersonalPathGameSuffix(const char* suffix) {
    m_personalPath = m_personalPathRoot + "\\" + suffix;
    m_personalApplicationDataPath = m_personalApplicationDataPathRoot + "\\" + suffix;
}
