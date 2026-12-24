#include "fc4_emit.h"
#undef FC4_EMIT
#define FC4_EMIT  // the headers' functions stay the game's own
#include "code/core/file/filemanager.h"
#include "code/core/file/ifilesystem.h"
#include "code/core/file/path.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(IFile*, OriginalFileOpen, "?FileOpen@CFileManager@@UEAAPEAVIFile@@PEBDH_N@Z", CFileManager* self,
             const char* fileName, int iOpenAccess, bool bRawAccess);

constexpr uint64 MAX_FILE_PATH_SIZE = 0x104;  // every caller's buffer has at least this

// P0111 (B0057). 180006F20
// The whole path has to fit. The original only looks at the name, and at nothing when it is told -1.
void CFileManager::MakeAbsoluteFromDataPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const {
    if (!fileNameToConvert || !fileNameOut)
        return;
    IFileSystem* fs = IFileSystem::GetInstance();
    const char* root = CNomadPath::GetInstance()->GetDataPath();
    if (strlen(root) + strlen(fileNameToConvert) >= (outSize >= 0 ? (uint64)outSize : MAX_FILE_PATH_SIZE)) {
        fileNameOut[0] = 0;
        EnhancedLog("files: a path is too long to be opened");
        return;
    }
    fs->MakeFullPath(fileNameOut, fileNameToConvert, root);
    fs->ConvertPath(fileNameOut, fileNameOut);
}

// P0111 (B0057). 1800186D0
// A name that isn't a full path is copied as it is, to be written to.
IFile* CFileManager::FileOpen(const char* fileName, int iOpenAccess, bool bRawAccess) {
    if ((iOpenAccess & IFileSystem::EOpenAccess_Write) && strlen(fileName) >= MAX_FILE_PATH_SIZE
        && !IFileSystem::GetInstance()->isFullPath(fileName)) {
        EnhancedLog("files: a path is too long to be opened");
        return nullptr;
    }
    return OriginalFileOpen(this, fileName, iOpenAccess, bRawAccess);
}

// P0111 (B0056). 1800030D0
// The original lets a name of just outSize characters pass, and writes its terminator one past the end. Else as in src/: the
// function can't be wrapped, because of the branch among its first bytes.
void CFileManager::FormatPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const {
    if (!fileNameToConvert || !fileNameOut)
        return;
    if (outSize >= 0 && strlen(fileNameToConvert) >= (uint64)outSize) {
        if (outSize)
            fileNameOut[0] = 0;
        return;
    }
    const char* in = fileNameToConvert;
    char* out = fileNameOut;
    if (*in == '\\') {
        in++;
        if (*in == '\\') {
            *out++ = '\\';
            *out++ = *in++;
        }
    }
    while (*in) {
        if (*in == '\\' || *in == '/') {
            if (in[1] == '\\' || in[1] == '/') {
                in++;
                continue;
            }
            *out = '\\';
        } else {
            *out = (char)tolower(*in);
        }
        in++;
        out++;
    }
    *out = 0;
}
