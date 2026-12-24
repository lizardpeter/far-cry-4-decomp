#include "code/core/file/ifilesystem.h"
#include "code/core/basic/md5.h"
#include "code/core/file/path.h"

// 18001BB30  code/core/file/ifilesystem.cpp:139
IFileSystem* IFileSystem::SetInstance(IFileSystem* instance) {
    IFileSystem* previous = ms_mainInstance;
    ms_mainInstance = instance;
    if (instance)
        instance->OnSetAsGlobalInstance();
    return previous;
}

// 180042220  code/core/file/ifilesystem.cpp:152
bool IFileSystem::InitRPC(ndString& rootpath, const ndString&) {
    rootpath = CNomadPath::GetInstance()->GetMainPath();
    return Initialise();
}

// 18001BB60  code/core/file/ifilesystem.cpp:160
bool IFileSystem::InitRPCWithVersion(ndString& rootpath, const ndString& platform, uint32, uint32) {
    return InitRPC(rootpath, platform);
}

// 18002E4A0  code/core/file/ifilesystem.cpp:168
bool IFileSystem::ReadPrivateRPC(uint64 pos, int file, ndVector<unsigned char>& out, uint32 size, uint32* read) {
    out.Resize(size);
    return ReadFileAt(pos, file, out.Begin(), out.Size(), read);
}

// 180021870  code/core/file/ifilesystem.cpp:176
bool IFileSystem::WritePrivateRPC(uint64 pos, int file, const ndVector<unsigned char>& data, uint32* written) {
    return WriteFileAt(pos, file, data.Begin(), data.Size(), written);
}

// 180038AA0  code/core/file/ifilesystem.cpp:183
void IFileSystem::MakeFullPathRPC(Gear::GearDefaultString& out, const char* path, const char* rootPath) {
    char buffer[MAX_FILE_PATH_SIZE];
    MakeFullPath(buffer, path, rootPath);
    out = buffer;
}

// 180038B30  code/core/file/ifilesystem.cpp:192
void IFileSystem::MakePathValidRPC(Gear::GearDefaultString& out, const char* path) {
    char buffer[MAX_FILE_PATH_SIZE];
    MakePathValid(buffer, path);
    out = buffer;
}

// 180038BC0  code/core/file/ifilesystem.cpp:201
void IFileSystem::ConvertPathRPC(const char* path, Gear::GearDefaultString& out) {
    char buffer[MAX_FILE_PATH_SIZE];
    ConvertPath(path, buffer);
    out = buffer;
}

// 18001BB70  code/core/file/ifilesystem.cpp:210
bool IFileSystem::ReadFileAt(uint64 pos, int file, void* buffer, uint32 size, uint32* read) {
    if (pos != ~0ull)  // then where the file is
        SetFilePointer(file, pos, ESeekMoveMode_Begin);
    return ReadFile(file, buffer, size, read);
}

// 18001BBE0  code/core/file/ifilesystem.cpp:219
bool IFileSystem::WriteFileAt(uint64 pos, int file, const void* buffer, uint32 size, uint32* written) {
    if (pos != ~0ull)
        SetFilePointer(file, pos, ESeekMoveMode_Begin);
    return WriteFile(file, buffer, size, written);
}

// 18001BC50  code/core/file/ifilesystem.cpp:228
bool IFileSystem::isFullPath(const char* szFilename) {
    return strchr(szFilename, ':') || (szFilename[0] == '\\' && szFilename[1] == '\\');
}

// 18001BC90  code/core/file/ifilesystem.cpp:247
bool IFileSystem::ExtractFilePart(const char* szSrc, const char* szDst, uint64 offset, uint64 size) {
    int src = OpenCreateFile(szSrc, EOpenAccess_Read);
    if (src == -1)
        return false;
    bool result = ExtractFilePartFromHandle(src, szDst, offset, size, nullptr);
    CloseFile(src);
    return result;
}

// 18002E510  code/core/file/ifilesystem.cpp:261  True once the target is open, whatever reading and writing do.
bool IFileSystem::ExtractFilePartFromHandle(int src, const char* szDst, uint64 offset, uint64 size, SMD5Digest* hash) {
    if (src == -1)
        return false;
    int dst = OpenCreateFile(szDst, EOpenAccess_Write);
    if (dst == -1)
        return false;
    ndVector<unsigned char> buffer;
    buffer.Resize(size);
    uint32 read = 0;
    uint32 written = 0;
    ReadFileAt(offset, src, buffer.Begin(), (uint32)size, &read);
    WriteFile(dst, buffer.Begin(), read, &written);
    CloseFile(dst);
    if (hash) {
        CMD5Hash md5;
        md5.Append(buffer.Begin(), read);
        md5.Finish(*hash);
    }
    return true;
}
