#include "code/core/file/ifilesystem.h"
#include "code/core/file/path.h"
#include "files/widepath.h"
#include "runtime/enhanced.h"

class CBinkRenderResourceSettings;
class CBinkRenderResource {
public:
    virtual void Initialize(const char* fileName, const CBinkRenderResourceSettings& settings);
};
FC4_ORIGINAL(void, OriginalInitialize,
             "?Initialize@CBinkRenderResource@@UEAAXPEBDAEBVCBinkRenderResourceSettings@@@Z", CBinkRenderResource* self,
             const char* fileName, const CBinkRenderResourceSettings& settings);

static bool IsAscii(const char* text) {
    while (*text > 0)
        text++;
    return !*text;
}

// The name in the ANSI code page, if that has all its characters.
static bool ToAnsi(const unsigned short* path, char (&out)[260]) {
    int lost = 0;
    return WideCharToMultiByte(kAnsi, kNoBestFitChars, path, -1, out, sizeof(out), nullptr, &lost) && !lost;
}

// P0113 (B0194). 1801812A0
// The Bink library only opens files by an ANSI name. It gets that or the short one.
void CBinkRenderResource::Initialize(const char* fileName, const CBinkRenderResourceSettings& settings) {
    const char* root = CNomadPath::GetInstance()->GetDataPath();
    IFileSystem* fs = IFileSystem::GetInstance();
    char path[260];
    if ((!IsAscii(root) || !IsAscii(fileName)) && strlen(root) + strlen(fileName) < sizeof(path)) {
        fs->MakeFullPath(path, fileName, root);
        WidePath wide(path);
        unsigned short shortPath[1024];
        uint32 length;
        if (fs->FileExist(path)
            && (ToAnsi(wide, path)
                || ((length = GetShortPathNameW(wide, shortPath, 1024)) != 0 && length < 1024 && ToAnsi(shortPath, path))))
            return OriginalInitialize(this, path, settings);
        EnhancedLog("files: a video can't be opened: its path has characters that Windows' ANSI code page lacks");
    }
    OriginalInitialize(this, fileName, settings);
}
