#include "code/core/file/path.h"
#include "files/widepath.h"

// P0113 (B0194). 180042260
// The original's search for the directory above the last "bin", without its 260-byte buffers. Nomad.ini is opened by its
// name in UTF-8.
void CNomadPath::ComputeMainPathFromExePath(const ndString& exe, ndString& main) {
    char path[1024];
    const char* from = exe.m_container.CStr();
    uint64 length = strlen(from);
    if (length >= sizeof(path)) {
        main = "";
        return;
    }
    memcpy(path, from, length + 1);
    char* p = path + length - 1;
    if (strstr(path, "bin")) {
        while (!strstr(p, "bin"))
            p--;
        *p-- = 0;
    }
    for (; p >= path && *p != '\\' && *p != '/'; p--)
        *p = 0;
    unsigned short found[1024];
    ndString ini = exe + "Nomad.ini";
    GetPrivateProfileStringW((const unsigned short*)L"NomadPath", (const unsigned short*)L"MainPath", WidePath(path), found,
                             1024, WidePath(ini.m_container.CStr()));
    char utf8[3 * 1024];
    WideToUtf8(found, utf8);
    main = utf8;
}
