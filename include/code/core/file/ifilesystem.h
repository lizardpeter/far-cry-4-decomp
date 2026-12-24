// IFileSystem: the device under the file manager. The PC build has CNativeFileSystem only.
#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "external/gear/string/geardefaultstring.h"

namespace Quark {
class MetaClass;
}
struct SMD5Digest;

class IFileSystemVisitor;

class IFileSystem {
public:
    static const uint32 MAX_FILE_PATH_SIZE = 260;

    enum EOpenAccess {
        EOpenAccess_Read = 0x0001,
        EOpenAccess_Write = 0x0002,
        EOpenAccess_WriteAppend = 0x0004,
        OpenAccess_ReadNoBuffering = 0x0008,
        OpenAccess_ReadSequential = 0x0010,
        OpenAccess_InMemory = 0x0020,          // our name: read whole, written back when closed (CMemoryFile)
        OpenAccess_SequentialWrite = 0x0040,   // our name: through a CSequentialWriter
        OpenAccess_UseRawFilePath = 0x0080,
        EOpenAccess_Attributes_Read = 0x0100,
        EOpenAccess_Attributes_Write = 0x0200,
        EOpenAccess_NoBadDisk = 0x0400,
        EOpenAccess_FormatSdat = 0x0800,
        EOpenAccess_DontWarn = 0x1000,
        EOpenAccess_NoSubFS = 0x2000,
        EOpenAccess_NoExtensionFormat = 0x4000,  // our name: the source extension isn't replaced
    };
    enum ESeekMoveMode {
        ESeekMoveMode_Cur = 0,
        ESeekMoveMode_End = 1,
        ESeekMoveMode_Begin = 2,
        ESeekMoveMode_Set = 2,
    };

    struct SFileInfo {
        uint64 lastWriteTime;
        uint64 fileSize;
    };
    struct SFullFileInfo : SFileInfo {
        uint64 creationTime;
        uint64 lastAccessTime;
        uint32 fileAttributes;  // 1 for a file, 0 for a directory; 1 for any handle
    };
    struct FileSystemPrefetchItem;

    // The compiler lays overloads out last declared first.
    virtual const Quark::MetaClass* GetQuarkMetaClass();
    virtual ~IFileSystem() {}
    virtual bool Initialise() = 0;
    virtual bool GetFileInfo(const char* fileName, SFileInfo& info) = 0;
    virtual bool GetFileInfo(const char* fileName, SFullFileInfo& info) = 0;
    virtual bool GetFileInfo(int handle, SFileInfo& info) = 0;
    virtual bool GetFileInfo(int handle, SFullFileInfo& info) = 0;
    virtual bool GetFileTime(const char* fileName, uint64& writeTime) = 0;
    virtual bool GetFileTime(int handle, uint64& writeTime) = 0;
    virtual bool GetFileTime(const char* fileName, uint64& creation, uint64& access, uint64& write) = 0;
    virtual bool GetFileTime(int handle, uint64& creation, uint64& access, uint64& write) = 0;
    virtual bool SetFileTime(const char* fileName, uint64 creation, uint64 access, uint64 write) = 0;
    virtual bool SetFileTime(int handle, uint64 creation, uint64 access, uint64 write) = 0;
    virtual int OpenCreateFile(const char* fileName, uint32 access) = 0;  // -1 when it fails
    virtual int OpenCreateFileForWrite(const char* fileName, uint64 size) = 0;
    virtual void CloseFile(int handle) = 0;
    virtual bool ReadFile(int handle, void* buffer, uint32 size, uint32* read) = 0;
    virtual bool WriteFile(int handle, const void* buffer, uint32 size, uint32* written) = 0;
    virtual bool DoCopyFile(const char* from, const char* to, bool failIfExists) = 0;
    virtual long long SetFilePointer(int handle, long long offset, ESeekMoveMode mode) = 0;
    virtual bool SetEndOfFile(int handle) = 0;
    virtual void FlushFile(int handle) = 0;
    virtual bool FileExist(const char* fileName) = 0;
    virtual long CompareFileTime(uint64 a, uint64 b) = 0;
    virtual uint64 GetFileSize(const char* fileName) = 0;
    virtual uint64 GetFileSize(int handle) = 0;
    virtual void MakeFullPath(char* out, const char* fileName, const char* directory) = 0;
    virtual bool Delete(const char* path, bool recursive) = 0;
    virtual bool DoDeleteFile(const char* fileName) = 0;
    virtual bool Move(const char* from, const char* to, bool overwrite) = 0;
    virtual bool RemoveDirectoryA(const char* path, bool recursive) = 0;
    virtual bool MakeSureDirectoryExist(const char* path) = 0;
    virtual void MakePathValid(char* out, const char* path) = 0;
    virtual void FindFiles(const char* pattern, ndVector<ndString>& files, bool giveFiles, bool giveDirectories,
                           bool recursive, int maximumSize, bool keepCase) = 0;
    virtual void HandleDamageDisk(const char* fileName, bool removableDevice) = 0;
    virtual void ConvertPath(const char* path, char* out) = 0;
    virtual bool GetFileAttributesA(const char* fileName, uint32& attributes) = 0;
    virtual bool SetFileAttributesA(const char* fileName, uint32 attributes) = 0;
    virtual bool ConvertFileTimeToSystemTime(uint64 time, unsigned short& day, unsigned short& month,
                                             unsigned short& year, unsigned short& hour, unsigned short& minutes,
                                             unsigned short& seconds) = 0;
    virtual void ReadError(int handle) = 0;
    virtual void DisableBadDisk(bool disable) = 0;
    virtual bool IsRemovableDevice(const char* path) = 0;
    virtual void Visit(IFileSystemVisitor& visitor, const char* pathWithFilter, bool visitFiles, bool visitDirectories,
                       bool recursive) = 0;
    virtual bool ReadFileAt(uint64 offset, int handle, void* buffer, uint32 size, uint32* read);
    virtual bool WriteFileAt(uint64 offset, int handle, const void* buffer, uint32 size, uint32* written);
    virtual bool ExtractFilePart(const char* from, const char* to, uint64 offset, uint64 size);
    virtual bool ExtractFilePartFromHandle(int handle, const char* to, uint64 offset, uint64 size, SMD5Digest* digest);
    virtual bool InitRPC(ndString&, const ndString&);
    virtual bool InitRPCWithVersion(ndString&, const ndString&, uint32, uint32);
    virtual void OnRPCConnection(const ndString&);
    virtual void OnDevPatchUpdate(const char*);
    virtual void OnSetAsGlobalInstance();
    virtual void Prefetch(const char* fileName);
    virtual void PrefetchContent(int handle, uint64 offset, uint64 size);
    virtual void PrefetchBatch(const ndVector<FileSystemPrefetchItem>& items);

    static IFileSystem* GetInstance();
    static IFileSystem* SetInstance(IFileSystem* instance);
    bool isFullPath(const char* szFilename);  // has a colon, or starts with two backslashes

private:
    // For the file server of the development tools.
    bool ReadPrivateRPC(uint64 pos, int file, ndVector<unsigned char>& out, uint32 size, uint32* read);
    bool WritePrivateRPC(uint64 pos, int file, const ndVector<unsigned char>& data, uint32* written);
    void MakeFullPathRPC(Gear::GearDefaultString& out, const char* path, const char* rootPath);
    void MakePathValidRPC(Gear::GearDefaultString& out, const char* path);
    void ConvertPathRPC(const char* path, Gear::GearDefaultString& out);

    FC4_EXTERN_MEMBER IFileSystem* ms_mainInstance;

protected:
    // Told of a file that couldn't be opened, or a disk that can't be read.
    FC4_EXTERN_MEMBER CSimpleCallback<void(const char*, bool, bool)> ms_fatalErrorFuncPointer;
};
