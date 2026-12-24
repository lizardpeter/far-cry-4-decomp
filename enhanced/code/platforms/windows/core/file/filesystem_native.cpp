#include "code/platforms/windows/core/file/filesystem_native.h"
#include "code/core/containers/stringutils.h"
#include "files/widepath.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalVisit, "?Visit@CNativeFileSystem@@UEAAXAEAVIFileSystemVisitor@@PEBD_N22@Z",
             CNativeFileSystem* self, IFileSystemVisitor& visitor, const char* pathWithFilter, bool visitFiles,
             bool visitDirectories, bool recursive);
FC4_ORIGINAL(bool, OriginalDelete, "?Delete@CNativeFileSystem@@UEAA_NPEBD_N@Z", CNativeFileSystem* self, const char* szPath,
             bool bRecursive);

constexpr uint32 kFileShareDelete = 4;  // FILE_SHARE_DELETE

static __forceinline uint64 ToTime(const FILETIME& time) { return ((uint64)time.dwHighDateTime << 32) + time.dwLowDateTime; }
static __forceinline FILETIME FromTime(uint64 time) { return {(uint32)time, (uint32)(time >> 32)}; }

// P0112 (B0193). Every function here is the original's, but for names in UTF-8 instead of the ANSI code page.

// 18005B350
bool CNativeFileSystem::GetFileInfo(const char* szFullPath, SFileInfo& fileInfo) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(WidePath(szFullPath), 0, &data))
        return false;
    fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
    fileInfo.fileSize = ((uint64)data.nFileSizeHigh << 32) + data.nFileSizeLow;
    return true;
}

// 18005B3B0
bool CNativeFileSystem::GetFileInfo(const char* szFullPath, SFullFileInfo& fileInfo) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(WidePath(szFullPath), 0, &data))
        return false;
    fileInfo.fileAttributes = !(data.dwFileAttributes & kFileAttributeDirectory);
    fileInfo.creationTime = ToTime(data.ftCreationTime);
    fileInfo.lastAccessTime = ToTime(data.ftLastAccessTime);
    fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
    fileInfo.fileSize = ((uint64)data.nFileSizeHigh << 32) + data.nFileSizeLow;
    return true;
}

// 18005B5A0
bool CNativeFileSystem::SetFileTime(const char* szFullPath, uint64 creationTime, uint64 lastAccessTime,
                                    uint64 lastWriteTime) {
    FILETIME creation = FromTime(creationTime);
    FILETIME lastAccess = FromTime(lastAccessTime);
    FILETIME lastWrite = FromTime(lastWriteTime);
    void* file = CreateFileW(WidePath(szFullPath), kFileWriteAttributes, kFileShareRead | kFileShareWrite, nullptr,
                             kOpenExisting, kFileAttributeNormal, nullptr);
    if (file == (void*)kInvalidHandle)
        return false;
    bool result = ::SetFileTime(file, &creation, &lastAccess, &lastWrite) != 0;
    CloseHandle(file);
    return result;
}

// 18005B810 (B0196)  Other programs may replace a file that is open, and no error text is made for a log that isn't there.
int CNativeFileSystem::OpenCreateFile(const char* szFullPath, uint32 openAccess) {
    uint32 access = 0;
    uint32 creation = 0;
    uint32 flags = kFileAttributeNormal;
    const uint32 anyRead = EOpenAccess_Read | EOpenAccess_Attributes_Read;
    if (openAccess & EOpenAccess_Read) {
        access |= kFileReadData;
        creation = kOpenExisting;
    }
    if (openAccess & EOpenAccess_Attributes_Read) {
        access |= kFileReadAttributes;
        creation = kOpenExisting;
    }
    if (openAccess & EOpenAccess_Write) {
        access |= kFileWriteData;
        creation = openAccess & anyRead ? kOpenAlways : kCreateAlways;
    }
    if (openAccess & EOpenAccess_Attributes_Write) {
        access |= kFileWriteAttributes;
        creation = openAccess & anyRead ? kOpenAlways : kCreateAlways;
    }
    if (openAccess & EOpenAccess_WriteAppend) {
        access |= kFileAppendData;
        creation = kOpenAlways;
    }
    if (openAccess & OpenAccess_ReadNoBuffering) {
        access |= kGenericRead;
        creation = kOpenExisting;
        flags |= kFileFlagNoBuffering;
    }
    if (openAccess & OpenAccess_ReadSequential) {
        access |= kGenericRead;
        creation = kOpenExisting;
        flags |= kFileFlagSequentialScan;
    }
    void* file = CreateFileW(WidePath(szFullPath), access, kFileShareRead | kFileShareWrite | kFileShareDelete, nullptr,
                             creation, flags, nullptr);
    if (file == (void*)kInvalidHandle && !(openAccess & (EOpenAccess_DontWarn | EOpenAccess_NoBadDisk)))
        HandleDamageDisk(szFullPath, true);
    return (int)(long long)file;  // a handle's upper half says nothing
}

// 18005BAC0
bool CNativeFileSystem::DoCopyFile(const char* existingFileName, const char* newFileName, bool failIfExists) {
    return CopyFileW(WidePath(existingFileName), WidePath(newFileName), failIfExists) != 0;
}

// 18005BB60
bool CNativeFileSystem::FileExist(const char* szFullPath) {
    return GetFileAttributesW(WidePath(szFullPath)) != kInvalidFileAttributes;
}

// 18005BC80
bool CNativeFileSystem::DoDeleteFile(const char* srcFullPath) { return DeleteFileW(WidePath(srcFullPath)) != 0; }

// 18005BCA0
bool CNativeFileSystem::Move(const char* srcFullPath, const char* destFullPath, bool overwriteIfExists) {
    if (overwriteIfExists && FileExist(destFullPath))
        DoDeleteFile(destFullPath);
    return MoveFileW(WidePath(srcFullPath), WidePath(destFullPath)) != 0;
}

// 180078530 (B0197)  The original looks for the last backslash and, without one, reads the character before the path.
bool CNativeFileSystem::Delete(const char* szPath, bool bRecursive) {
    if (!bRecursive || strchr(szPath, '\\'))
        return OriginalDelete(this, szPath, bRecursive);
    return OriginalDelete(this, (ndString(".\\") + szPath).m_container.CStr(), true);
}

// 180075E60
bool CNativeFileSystem::RemoveDirectoryA(const char* szDirectoryPath, bool forceDelete) {
    if ((GetFileAttributesW(WidePath(szDirectoryPath)) & kFileAttributeDirectory) != kFileAttributeDirectory)
        return false;
    bool result = true;
    ndString directory = ndString(szDirectoryPath) + "\\";
    ndString pattern = directory + "*.*";
    ndVector<ndString> files;
    CNativeFileSystem::FindFiles(pattern.m_container.CStr(), files, true, false, false, 0, false);
    for (uint32 i = 0; i < files.Size(); i++) {
        WidePath file((directory + files[i]).m_container.CStr());
        if (forceDelete && (GetFileAttributesW(file) & kFileAttributeReadOnly))
            SetFileAttributesW(file, kFileAttributeNormal);
        result &= DeleteFileW(file) != 0;
    }
    files.ClearAndFree();
    CNativeFileSystem::FindFiles(pattern.m_container.CStr(), files, false, true, false, 0, false);
    for (uint32 i = 0; i < files.Size(); i++)
        result &= CNativeFileSystem::RemoveDirectoryA((directory + files[i]).m_container.CStr(), forceDelete);
    result &= RemoveDirectoryW(WidePath(szDirectoryPath)) != 0;
    return result;
}

// 18005BD00 (B0195)  The original copies the path to 0x110 bytes, whatever its length.
bool CNativeFileSystem::MakeSureDirectoryExist(const char* filename) {
    WidePath wide(filename);
    unsigned short* path = wide.Get();
    if (*filename && !*path)
        return false;
    auto isSlash = [](unsigned short c) { return c == '\\' || c == '/'; };
    unsigned short* end = path;
    for (unsigned short* p = path; *p; p++) {
        if (isSlash(*p))
            end = p + 1;
    }
    if (end == path)
        return true;
    *end = 0;
    if (GetFileAttributesW(path) != kInvalidFileAttributes)
        return true;
    bool result = true;
    for (unsigned short* p = path; *p; p++) {
        unsigned short c = *p;
        if (!isSlash(c))
            continue;
        *p = 0;
        result = CreateDirectoryW(path, nullptr) || GetLastError() == kErrorAlreadyExists;
        *p = c;
    }
    return result;
}

// 18005BE90
bool CNativeFileSystem::SetFileAttributesA(const char* szFilename, uint32 fileAttributes) {
    return SetFileAttributesW(WidePath(szFilename), fileAttributes) != 0;
}

// 18005BEB0
bool CNativeFileSystem::GetFileAttributesA(const char* szFilename, uint32& fileAttributes) {
    fileAttributes = GetFileAttributesW(WidePath(szFilename));
    return fileAttributes != kInvalidFileAttributes;
}

// Takes the name from the path itself. The original takes it at the directory's length in UTF-16, from the path in UTF-8.
class NameOfPath : public IFileSystemVisitor {
public:
    explicit NameOfPath(IFileSystemVisitor& visitor) : m_visitor(visitor) {}
    bool EnterDirectory(const char* path, const char*) override { return m_visitor.EnterDirectory(path, Name(path)); }
    bool VisitFile(const char* path, const char*) override { return m_visitor.VisitFile(path, Name(path)); }
    bool VisitDirectory(const char* path, const char*) override { return m_visitor.VisitDirectory(path, Name(path)); }
    void ExitDirectory() override { m_visitor.ExitDirectory(); }

private:
    static const char* Name(const char* path) {
        const char* name = path;
        for (; *path; path++) {
            if (*path == '\\' || *path == '/' || *path == ':')
                name = path + 1;
        }
        return name;
    }
    IFileSystemVisitor& m_visitor;
};

// P0112 (B0192). 1800764A0
void CNativeFileSystem::Visit(IFileSystemVisitor& visitor, const char* pathWithFilter, bool visitFiles,
                              bool visitDirectories, bool recursive) {
    NameOfPath named(visitor);
    OriginalVisit(this, named, pathWithFilter, visitFiles, visitDirectories, recursive);
}

// P0112 (B0192). 180015640
// Lower case for ASCII only. The original's table is Latin-1's, which changes the first byte of nearly every other letter
// in UTF-8: the path was then no file's.
bool CVectorFileSystemVisitor::VisitFile(const char* path, const char* name) {
    m_files.InlinePushBack(ndString());
    ndString& file = m_files.End()[-1];
    file = m_fullPath ? path : name;
    if (!m_keepCase) {
        for (char* c = const_cast<char*>(file.m_container.CStr()); *c; c++) {
            if (*c >= 'A' && *c <= 'Z')
                *c += 'a' - 'A';
        }
    }
    return !m_maximum || m_files.Size() < m_maximum;
}
