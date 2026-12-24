#include "code/core/file/path.h"
#include "fc4_win32_file.h"

// 180034960  code/core/file/path.cpp:22
CNomadPath::~CNomadPath() {}

// 180042260  code/core/file/path.cpp:26  The directory above the last "bin", unless Nomad.ini beside the exe says so.
void CNomadPath::ComputeMainPathFromExePath(const ndString& exe, ndString& main) {
    char defaultPath[260];  // our name and sizes
    char path[260];
    strcpy(defaultPath, exe.m_container.CStr());
    char* p = defaultPath + strlen(defaultPath) - 1;
    if (strstr(defaultPath, "bin")) {
        while (!strstr(p, "bin"))
            p--;
        *p-- = 0;
    }
    for (; p >= defaultPath && *p != '\\' && *p != '/'; p--)
        *p = 0;
    strcpy(path, defaultPath);
    ndString ini = exe + "Nomad.ini";
    GetPrivateProfileStringA("NomadPath", "MainPath", defaultPath, path, 260, ini.m_container.CStr());
    main = path;
}

// 180042BA0  code/core/file/path.cpp:60
void CNomadPath::ResetWithPath(const char* mainPath) {
    m_mainPath = mainPath;
    m_generatedDataSubDir = "generated";
    m_generatedDataDirPath = m_generatedDataSubDir + "\\";
    ResetWithPath_Native(mainPath);
}

// 18003E9C0  code/core/file/path.cpp:113
void CNomadPath::ExtractUserPaths(ndString& path) {
    uint64 first = path.Find('%');
    if (first == ndString::npos)
        return;
    uint64 last = path.m_container.Find('%', first + 1);
    if (last == ndString::npos)
        return;
    const char* replacement;
    if (path.m_container.Compare(first + 1, last - first - 1, "APPDATA") == 0)
        replacement = ms_instance->GetPersonalApplicationDataPath();
    else if (path.m_container.Compare(first + 1, last - first - 1, "MYDOCS") == 0)
        replacement = ms_instance->GetPersonalPath();
    else
        return;
    path.Erase(first, last - first + 1);
    path.m_container.InsertFrom(replacement, first, ndString::npos);
}

// 180072320  code/core/file/path.h:202
void CNomadPath::SetGenericDataPath(const char* path) {
    m_genericDataPath = path;
    if (m_genericDataPath.m_container.Empty())
        m_genericGeneratedDataDirPath.m_container.Release();
    else
        m_genericGeneratedDataDirPath = m_genericDataPath + m_generatedDataSubDir.m_container.CStr() + "\\";
}
