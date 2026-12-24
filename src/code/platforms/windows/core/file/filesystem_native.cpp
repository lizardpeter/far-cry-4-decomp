// The path is ours: the PC prototype doesn't say where its version was. Lines are those of the Xbox 360's,
// code/platforms/xenon/core/file/filesystem_native.cpp.
#include "code/platforms/windows/core/file/filesystem_native.h"
#include "code/core/containers/stringutils.h"
#include "fc4_win32_file.h"

static __forceinline void* ToHandle(int file) { return (void*)(long long)file; }  // our name
static __forceinline uint64 ToTime(const FILETIME& time) {                          // our name
    return ((uint64)time.dwHighDateTime << 32) + time.dwLowDateTime;
}
static __forceinline FILETIME FromTime(uint64 time) {  // our name
    FILETIME fileTime;
    fileTime.dwLowDateTime = (uint32)time;
    fileTime.dwHighDateTime = (uint32)(time >> 32);
    return fileTime;
}
template <class Info> static __forceinline uint64 ToSize(const Info& info) {  // our name
    return ((uint64)info.nFileSizeHigh << 32) + info.nFileSizeLow;
}

// 180003210
CCounterFileSystemVisitor::CCounterFileSystemVisitor(unsigned int maximum) : m_maximum(maximum), m_count(0) {}

// 180003230
bool CCounterFileSystemVisitor::VisitFile(const char*, const char*) {
    m_count++;
    return !m_maximum || m_count < m_maximum;
}

// 180003250  folded with CVectorFileSystemVisitor's
bool CCounterFileSystemVisitor::VisitDirectory(const char* path, const char* name) { return VisitFile(path, name); }

// 180005AC0
CVectorFileSystemVisitor::CVectorFileSystemVisitor(ndVector<ndString>& files, bool fullPath, unsigned int maximum,
                                                   bool keepCase)
    : m_files(files), m_fullPath(fullPath), m_maximum(maximum), m_keepCase(keepCase) {}

// 180015640
bool CVectorFileSystemVisitor::VisitFile(const char* path, const char* name) {
    m_files.InlinePushBack(ndString());
    ndString& file = m_files.End()[-1];
    file = m_fullPath ? path : name;
    if (!m_keepCase)
        file.m_container.ToLower();
    return !m_maximum || m_files.Size() < m_maximum;
}

// 180003250
bool CVectorFileSystemVisitor::VisitDirectory(const char* path, const char* name) { return VisitFile(path, name); }

// 180071A20  `path` ends in a slash and is the same when it returns; `filter` is a pattern for the names. The name alone
// is taken at the path's length in UTF-16, from the UTF-8 one.
bool VisitHelper(IFileSystemVisitor& visitor, ndWString& path, const ndWString& filter, bool visitFiles,
                 bool visitDirectories, bool recursive, ndString& utf8) {
    int pathLength = (int)path.m_container.Length();
    WIN32_FIND_DATAW data;
    path += filter;
    void* find = FindFirstFileW(path.m_container.CStr(), &data);
    path.Resize(pathLength);
    bool goOn = true;
    if (find != (void*)kInvalidHandle) {
        do {
            if (data.cFileName[0] == '.')
                continue;
            if (data.dwFileAttributes & kFileAttributeDirectory) {
                if (visitDirectories) {
                    path.m_container.Append(data.cFileName);
                    ndStringUtils::Wide2Char(utf8, path);
                    goOn = visitor.VisitDirectory(utf8.c_str(), utf8.c_str() + pathLength);
                    path.Resize(pathLength);
                }
            } else if (visitFiles) {
                path.m_container.Append(data.cFileName);
                ndStringUtils::Wide2Char(utf8, path);
                goOn = visitor.VisitFile(utf8.c_str(), utf8.c_str() + pathLength);
                path.Resize(pathLength);
            }
            if (!goOn)
                break;
        } while (FindNextFileW(find, &data));
        FindClose(find);
        if (!goOn)
            return false;
    }
    if (recursive) {
        path += (unsigned short)'*';
        find = FindFirstFileW(path.m_container.CStr(), &data);
        path.Resize(pathLength);
        if (find != (void*)kInvalidHandle) {
            do {
                if (data.cFileName[0] == '.' || !(data.dwFileAttributes & kFileAttributeDirectory))
                    continue;
                path.m_container.Append(data.cFileName);
                ndStringUtils::Wide2Char(utf8, path);
                goOn = visitor.EnterDirectory(utf8.c_str(), utf8.c_str() + pathLength);
                if (goOn) {
                    path += (unsigned short)'\\';
                    goOn = VisitHelper(visitor, path, filter, visitFiles, visitDirectories, true, utf8);
                    visitor.ExitDirectory();
                }
                path.Resize(pathLength);
                if (!goOn)
                    break;
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
    }
    return goOn;
}

// 18005B350  filesystem_native.cpp:93
bool CNativeFileSystem::GetFileInfo(const char* szFullPath, SFileInfo& fileInfo) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(szFullPath, 0, &data))
        return false;
    fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
    fileInfo.fileSize = ToSize(data);
    return true;
}

// 18005B3B0  filesystem_native.cpp:106
bool CNativeFileSystem::GetFileInfo(const char* szFullPath, SFullFileInfo& fileInfo) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(szFullPath, 0, &data))
        return false;
    fileInfo.fileAttributes = !(data.dwFileAttributes & kFileAttributeDirectory);
    fileInfo.creationTime = ToTime(data.ftCreationTime);
    fileInfo.lastAccessTime = ToTime(data.ftLastAccessTime);
    fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
    fileInfo.fileSize = ToSize(data);
    return true;
}

// 18005B440  filesystem_native.cpp:129
bool CNativeFileSystem::GetFileInfo(int hFile, SFileInfo& fileInfo) {
    BY_HANDLE_FILE_INFORMATION data;
    int result = GetFileInformationByHandle(ToHandle(hFile), &data);
    if (result) {
        fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
        fileInfo.fileSize = ToSize(data);
    }
    return result != 0;
}

// 18005B490  filesystem_native.cpp:142
bool CNativeFileSystem::GetFileInfo(int hFile, SFullFileInfo& fileInfo) {
    BY_HANDLE_FILE_INFORMATION data;
    int result = GetFileInformationByHandle(ToHandle(hFile), &data);
    if (result) {
        fileInfo.fileAttributes = 1;
        fileInfo.creationTime = ToTime(data.ftCreationTime);
        fileInfo.lastAccessTime = ToTime(data.ftLastAccessTime);
        fileInfo.lastWriteTime = ToTime(data.ftLastWriteTime);
        fileInfo.fileSize = ToSize(data);
    }
    return result != 0;
}

// 18005B510  filesystem_native.cpp:158
bool CNativeFileSystem::GetFileTime(const char* szFullPath, uint64& lastWriteTime) {
    SFileInfo info;
    if (!GetFileInfo(szFullPath, info))
        return false;
    lastWriteTime = info.lastWriteTime;
    return true;
}

// 18005B540  filesystem_native.cpp:169
bool CNativeFileSystem::GetFileTime(const char* szFullPath, uint64& creationTime, uint64& lastAccessTime,
                                    uint64& lastWriteTime) {
    SFullFileInfo info;
    if (!GetFileInfo(szFullPath, info))
        return false;
    creationTime = info.creationTime;
    lastAccessTime = info.lastAccessTime;
    lastWriteTime = info.lastWriteTime;
    return true;
}

// 18005B5A0  filesystem_native.cpp:182
bool CNativeFileSystem::SetFileTime(const char* szFullPath, uint64 creationTime, uint64 lastAccessTime,
                                    uint64 lastWriteTime) {
    FILETIME creation = FromTime(creationTime);
    FILETIME lastAccess = FromTime(lastAccessTime);
    FILETIME lastWrite = FromTime(lastWriteTime);
    int file = (int)(long long)CreateFileA(szFullPath, kFileWriteAttributes, kFileShareRead | kFileShareWrite, nullptr,
                                           kOpenExisting, kFileAttributeNormal, nullptr);
    bool result = false;
    if (file != -1)
        result = ::SetFileTime(ToHandle(file), &creation, &lastAccess, &lastWrite) != 0;
    CloseHandle(ToHandle(file));
    return result;
}

// 18005B650  filesystem_native.cpp:198
bool CNativeFileSystem::GetFileTime(int hFile, uint64& lastWriteTime) {
    SFileInfo info;
    if (!GetFileInfo(hFile, info))
        return false;
    lastWriteTime = info.lastWriteTime;
    return true;
}

// 18005B680  filesystem_native.cpp:209
bool CNativeFileSystem::GetFileTime(int hFile, uint64& creationTime, uint64& lastAccessTime, uint64& lastWriteTime) {
    FILETIME creation, lastAccess, lastWrite;
    bool result = ::GetFileTime(ToHandle(hFile), &creation, &lastAccess, &lastWrite) != 0;
    if (result) {
        creationTime = ToTime(creation);
        lastAccessTime = ToTime(lastAccess);
        lastWriteTime = ToTime(lastWrite);
    }
    return result;
}

// 18005B700  filesystem_native.cpp:222
bool CNativeFileSystem::SetFileTime(int hFile, uint64 creationTime, uint64 lastAccessTime, uint64 lastWriteTime) {
    FILETIME creation = FromTime(creationTime);
    FILETIME lastAccess = FromTime(lastAccessTime);
    FILETIME lastWrite = FromTime(lastWriteTime);
    return ::SetFileTime(ToHandle(hFile), &creation, &lastAccess, &lastWrite) != 0;
}

// 18005B760  filesystem_native.cpp:231
bool CNativeFileSystem::ConvertFileTimeToSystemTime(uint64 fileTime, unsigned short& day, unsigned short& month,
                                                    unsigned short& year, unsigned short& hour, unsigned short& minutes,
                                                    unsigned short& seconds) {
    FILETIME time = FromTime(fileTime);
    FILETIME local;
    SYSTEMTIME system;
    FileTimeToLocalFileTime(&time, &local);
    bool result = FileTimeToSystemTime(&local, &system) != 0;
    if (result) {
        day = system.wDay;
        month = system.wMonth;
        year = system.wYear;
        hour = system.wHour;
        minutes = system.wMinute;
        seconds = system.wSecond;
    }
    return result;
}

// 18005B810  filesystem_native.cpp:254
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
    void* file = CreateFileA(szFullPath, access, kFileShareRead | kFileShareWrite, nullptr, creation, flags, nullptr);
    if (file == (void*)kInvalidHandle && !(openAccess & EOpenAccess_DontWarn)) {
        char message[256] = "";  // for the log, which this build doesn't have
        FormatMessageA(kFormatMessageFromSystem | kFormatMessageIgnoreInserts, nullptr, GetLastError(), 0x400, message,
                       sizeof(message), nullptr);
        if (message[0]) {
            uint64 end = strlen(message);
            while (message[end - 1] == '\n' || message[end - 1] == '\r')
                end--;
            message[end] = 0;
        }
        if (!(openAccess & EOpenAccess_NoBadDisk))
            HandleDamageDisk(szFullPath, true);
    }
    return (int)(long long)file;
}

// 18005B9B0  filesystem_native.cpp:342  makes the file that long at once, then goes back to its start
int CNativeFileSystem::OpenCreateFileForWrite(const char* szFullPath, uint64 fileSize) {
    int file = OpenCreateFile(szFullPath, EOpenAccess_Write);
    if (file != -1) {
        SetFilePointer(file, fileSize, ESeekMoveMode_Begin);
        SetFilePointer(file, 0, ESeekMoveMode_Begin);
    }
    return file;
}

// 18005BA20  filesystem_native.cpp:354
void CNativeFileSystem::CloseFile(int file) {
    if (CloseHandle(ToHandle(file)))
        SetLastError(0);
}

// 18005BA40  filesystem_native.cpp:371
bool CNativeFileSystem::ReadFile(int file, void* pBuffer, uint32 nNumberOfBytesToRead, uint32* pNumberOfBytesRead) {
    return ::ReadFile(ToHandle(file), pBuffer, nNumberOfBytesToRead, pNumberOfBytesRead, nullptr) != 0;
}

// 18005BA80  filesystem_native.cpp:389
bool CNativeFileSystem::WriteFile(int hFile, const void* pBuffer, uint32 nNumberOfBytesToWrite,
                                  uint32* pNumberOfBytesWritten) {
    return ::WriteFile(ToHandle(hFile), pBuffer, nNumberOfBytesToWrite, pNumberOfBytesWritten, nullptr) != 0;
}

// 18005BAC0  filesystem_native.cpp:402
bool CNativeFileSystem::DoCopyFile(const char* existingFileName, const char* newFileName, bool failIfExists) {
    return CopyFileA(existingFileName, newFileName, failIfExists) != 0;
}

// 18005BAF0  filesystem_native.cpp:407  -1 when it fails
long long CNativeFileSystem::SetFilePointer(int file, long long distanceToMove, ESeekMoveMode moveMethod) {
    static const int s_seekConversionTable[] = {1, 2, 0};  // FILE_CURRENT, FILE_END, FILE_BEGIN
    long long position = -1;
    SetFilePointerEx(ToHandle(file), distanceToMove, &position, s_seekConversionTable[moveMethod]);
    return position;
}

// 18005BB30  filesystem_native.cpp:472
bool CNativeFileSystem::SetEndOfFile(int file) { return ::SetEndOfFile(ToHandle(file)) != 0; }

// 18005BB50  filesystem_native.cpp:477
void CNativeFileSystem::FlushFile(int file) { FlushFileBuffers(ToHandle(file)); }

// 18005BB60  filesystem_native.cpp:482
bool CNativeFileSystem::FileExist(const char* szFullPath) {
    return ::GetFileAttributesA(szFullPath) != kInvalidFileAttributes;
}

// 18005BB80  filesystem_native.cpp:488
long CNativeFileSystem::CompareFileTime(uint64 fileTime1, uint64 fileTime2) {
    if (fileTime1 < fileTime2)
        return -1;
    return fileTime1 > fileTime2;
}

// 18005BBA0  filesystem_native.cpp:504  0xFFFFFFFF, not -1, when there is no such file
uint64 CNativeFileSystem::GetFileSize(const char* szFullPath) {
    SFileInfo info;
    return GetFileInfo(szFullPath, info) ? info.fileSize : 0xFFFFFFFF;
}

// 18005BBD0  filesystem_native.cpp:514
uint64 CNativeFileSystem::GetFileSize(int hFile) {
    long long size = 0;
    GetFileSizeEx(ToHandle(hFile), &size);
    return size;
}

// 18005BC00  filesystem_native.cpp:522
void CNativeFileSystem::MakeFullPath(char* userBuf, const char* path, const char* rootPath) {
    if (isFullPath(path) || *path == '.') {
        strcpy(userBuf, path);
        return;
    }
    if (*path == '\\' || *path == '/')
        path++;
    sprintf(userBuf, "%s%s", rootPath, path);
}

// 180078530  filesystem_native.cpp:539  the files that match, here or in the directories that match too; the
// directories stay. Without a backslash in szPath, the pattern for those starts a character too early.
bool CNativeFileSystem::Delete(const char* szPath, bool bRecursive) {
    bool result = true;
    ndVector<ndString> files;
    CNativeFileSystem::FindFiles(szPath, files, true, false, false, 0, false);
    ndString directory(szPath);
    int slash = (int)directory.ReverseFind('\\');
    directory = directory.Substr(0, slash + 1);
    ndString filter(szPath + slash);
    for (uint32 i = 0; i < files.Size(); i++) {
        ndString path = directory + files[i];
        ndWString file;
        ndStringUtils::Char2Wide(file, path);
        result &= DeleteFileW(file.m_container.CStr()) != 0;
    }
    if (bRecursive) {
        files.ClearAndFree();
        CNativeFileSystem::FindFiles(szPath, files, false, true, false, 0, false);
        for (uint32 i = 0; i < files.Size(); i++)
            result &= Delete((directory + files[i] + filter).m_container.CStr(), bRecursive);
    }
    return result;
}

// 18005BC80  filesystem_native.cpp:584
bool CNativeFileSystem::DoDeleteFile(const char* srcFullPath) { return DeleteFileA(srcFullPath) != 0; }

// 18005BCA0  filesystem_native.cpp:589
bool CNativeFileSystem::Move(const char* srcFullPath, const char* destFullPath, bool overwriteIfExists) {
    if (overwriteIfExists && FileExist(destFullPath))
        DoDeleteFile(destFullPath);
    return MoveFileA(srcFullPath, destFullPath) != 0;
}

// 180075E60  filesystem_native.cpp:605  with everything in it; forceDelete: read-only files too
bool CNativeFileSystem::RemoveDirectoryA(const char* szDirectoryPath, bool forceDelete) {
    bool result = false;
    ndString directory(szDirectoryPath);
    if ((::GetFileAttributesA(szDirectoryPath) & kFileAttributeDirectory) == kFileAttributeDirectory) {
        result = true;
        ndString pattern = directory + "\\*.*";
        ndVector<ndString> files;
        CNativeFileSystem::FindFiles(pattern.m_container.CStr(), files, true, false, false, 0, false);
        for (uint32 i = 0; i < files.Size(); i++) {
            ndString path = directory + "\\" + files[i];
            if (forceDelete && (::GetFileAttributesA(path.m_container.CStr()) & kFileAttributeReadOnly))
                ::SetFileAttributesA(path.m_container.CStr(), kFileAttributeNormal);
            ndWString file;
            ndStringUtils::Char2Wide(file, path);
            result &= DeleteFileW(file.m_container.CStr()) != 0;
        }
        ndVector<ndString> directories;
        CNativeFileSystem::FindFiles(pattern.m_container.CStr(), directories, false, true, false, 0, false);
        for (uint32 i = 0; i < directories.Size(); i++) {
            ndString path = directory + "\\" + directories[i];
            result &= CNativeFileSystem::RemoveDirectoryA(path.m_container.CStr(), forceDelete);
        }
        ndWString wide;
        ndStringUtils::Char2Wide(wide, directory);
        result &= RemoveDirectoryW(wide.m_container.CStr()) != 0;
    }
    return result;
}

// 18005BD00  filesystem_native.cpp:643  every directory of the path up to its last slash
bool CNativeFileSystem::MakeSureDirectoryExist(const char* filename) {
    bool result = true;
    char path[260];  // our size: at least this, and nothing checks it
    char* lastSlash = nullptr;
    char* to = path;
    for (; *filename; filename++, to++) {
        if (*filename == '\\' || *filename == '/')
            lastSlash = to;
        *to = *filename;
    }
    if (!lastSlash)
        return true;
    lastSlash[1] = 0;
    if (FileExist(path))
        return true;
    for (char* p = path; *p; p++) {
        char c = *p;
        if (c != '\\' && c != '/')
            continue;
        *p = 0;
        result = CreateDirectoryA(path, nullptr) == 1 || GetLastError() == kErrorAlreadyExists;
        *p = c;
    }
    return result;
}

// 1800764A0
void CNativeFileSystem::Visit(IFileSystemVisitor& visitor, const char* pathWithFilter, bool visitFiles,
                              bool visitDirectories, bool recursive) {
    ndWString path;
    ndStringUtils::Char2Wide(path, pathWithFilter);
    ndWString filter;
    uint64 i = path.m_container.Length() - 1;
    for (; i != ~0ull; i--) {
        unsigned short c = path.m_container.CStr()[i];
        if (c == '\\' || c == ':' || c == '/')
            break;
    }
    if (i == ~0ull) {
        path.m_container.Swap(filter.m_container);
    } else {
        filter = path.m_container.CStr() + i + 1;
        path.Resize(i + 1);
    }
    ndString utf8;
    VisitHelper(visitor, path, filter, visitFiles, visitDirectories, recursive, utf8);
}

// 1800679E0  filesystem_native.cpp:828  counts first, to make room once. The names are full paths when recursive.
void CNativeFileSystem::FindFiles(const char* fileName, ndVector<ndString>& fileList, bool giveFiles,
                                  bool giveDirectories, bool recursive, int maximumSize, bool keepCase) {
    CCounterFileSystemVisitor counter(maximumSize);
    Visit(counter, fileName, giveFiles, giveDirectories, recursive);
    fileList.Reserve(fileList.Size() + counter.GetCount());
    CVectorFileSystemVisitor files(fileList, recursive, maximumSize, keepCase);
    Visit(files, fileName, giveFiles, giveDirectories, recursive);
}

// 180064160  filesystem_native.cpp:835
void CNativeFileSystem::HandleDamageDisk(const char* szFilename, bool removableDevice) {
    GetLastError();
    if (ms_fatalErrorFuncPointer.IsValid())
        ms_fatalErrorFuncPointer(szFilename, removableDevice, false);
}

// 18005BE10  filesystem_native.cpp:886  Lower case, single backslashes, but a network path keeps its two; a single one in
// front is dropped.
void CNativeFileSystem::ConvertPath(const char* szFilePathToConvert, char* szFilePathOut) {
    if (*szFilePathToConvert == '\\') {
        szFilePathToConvert++;
        if (*szFilePathToConvert == '\\') {
            *szFilePathOut++ = '\\';
            *szFilePathOut++ = *szFilePathToConvert++;
        }
    }
    while (*szFilePathToConvert) {
        char c = *szFilePathToConvert;
        if (c == '\\' || c == '/') {
            char next = szFilePathToConvert[1];
            if (next == '\\' || next == '/') {
                szFilePathToConvert++;
                continue;
            }
        }
        *szFilePathOut = c == '/' ? '\\' : (char)tolower(c);
        szFilePathToConvert++;
        szFilePathOut++;
    }
    *szFilePathOut = 0;
}

// 18005BE90  filesystem_native.cpp:917
bool CNativeFileSystem::SetFileAttributesA(const char* szFilename, uint32 fileAttributes) {
    return ::SetFileAttributesA(szFilename, fileAttributes) != 0;
}

// 18005BEB0  filesystem_native.cpp:927
bool CNativeFileSystem::GetFileAttributesA(const char* szFilename, uint32& fileAttributes) {
    fileAttributes = ::GetFileAttributesA(szFilename);
    return fileAttributes != kInvalidFileAttributes;
}

// 18005BED0  filesystem_native.cpp:939
void CNativeFileSystem::ReadError(int) {
    char message[256] = "";  // for the log, which this build doesn't have
    sprintf(message, "Bad disc... %u", GetLastError());
    HandleDamageDisk("Unknown file with ReadFile()", true);
}

// 18005BF20  filesystem_native.cpp:957
void CNativeFileSystem::MakePathValid(char* fixedFullPath, const char* fullPath) { strcpy(fixedFullPath, fullPath); }
