// CNativeFileSystem: the file system over Win32's functions. The path is ours: the PC prototype doesn't say where its
// version was. Handles are kept as int.
#pragma once
#include "code/core/file/ifilesystem.h"

// What IFileSystem::Visit calls. A false ends the visit, or keeps it out of a directory.
class IFileSystemVisitor {
public:
    // The path from the directory the visit started in, and the name alone.
    virtual bool EnterDirectory(const char* path, const char* name) = 0;
    virtual bool VisitFile(const char* path, const char* name) = 0;
    virtual bool VisitDirectory(const char* path, const char* name) = 0;
    virtual void ExitDirectory() = 0;
};

class CCounterFileSystemVisitor : public IFileSystemVisitor {
public:
    CCounterFileSystemVisitor(unsigned int maximum);  // 0: no maximum
    bool EnterDirectory(const char* path, const char* name) override;
    bool VisitFile(const char* path, const char* name) override;
    bool VisitDirectory(const char* path, const char* name) override;
    void ExitDirectory() override;
    __forceinline unsigned int GetCount() const { return m_count; }

private:
    unsigned int m_maximum;  // our names
    unsigned int m_count;
};
FC4_SIZE(CCounterFileSystemVisitor, 0x10);

class CVectorFileSystemVisitor : public IFileSystemVisitor {
public:
    CVectorFileSystemVisitor(ndVector<ndString>& files, bool fullPath, unsigned int maximum, bool keepCase);
    bool EnterDirectory(const char* path, const char* name) override;
    bool VisitFile(const char* path, const char* name) override;
    bool VisitDirectory(const char* path, const char* name) override;
    void ExitDirectory() override;

private:
    ndVector<ndString>& m_files;  // our names
    bool m_fullPath;
    unsigned int m_maximum;
    bool m_keepCase;
};
FC4_SIZE(CVectorFileSystemVisitor, 0x20);

class CNativeFileSystem : public IFileSystem {
public:
    const Quark::MetaClass* GetQuarkMetaClass() override;
    bool Initialise() override { return true; }
    bool GetFileInfo(const char* szFullPath, SFileInfo& fileInfo) override;
    bool GetFileInfo(const char* szFullPath, SFullFileInfo& fileInfo) override;
    bool GetFileInfo(int hFile, SFileInfo& fileInfo) override;
    bool GetFileInfo(int hFile, SFullFileInfo& fileInfo) override;
    bool GetFileTime(const char* szFullPath, uint64& lastWriteTime) override;
    bool GetFileTime(int hFile, uint64& lastWriteTime) override;
    bool GetFileTime(const char* szFullPath, uint64& creationTime, uint64& lastAccessTime, uint64& lastWriteTime) override;
    bool GetFileTime(int hFile, uint64& creationTime, uint64& lastAccessTime, uint64& lastWriteTime) override;
    bool SetFileTime(const char* szFullPath, uint64 creationTime, uint64 lastAccessTime, uint64 lastWriteTime) override;
    bool SetFileTime(int hFile, uint64 creationTime, uint64 lastAccessTime, uint64 lastWriteTime) override;
    int OpenCreateFile(const char* szFullPath, uint32 openAccess) override;
    int OpenCreateFileForWrite(const char* szFullPath, uint64 fileSize) override;
    void CloseFile(int file) override;
    bool ReadFile(int file, void* pBuffer, uint32 nNumberOfBytesToRead, uint32* pNumberOfBytesRead) override;
    bool WriteFile(int hFile, const void* pBuffer, uint32 nNumberOfBytesToWrite, uint32* pNumberOfBytesWritten) override;
    bool DoCopyFile(const char* existingFileName, const char* newFileName, bool failIfExists) override;
    long long SetFilePointer(int file, long long distanceToMove, ESeekMoveMode moveMethod) override;
    bool SetEndOfFile(int file) override;
    void FlushFile(int file) override;
    bool FileExist(const char* szFullPath) override;
    long CompareFileTime(uint64 fileTime1, uint64 fileTime2) override;
    uint64 GetFileSize(const char* szFullPath) override;
    uint64 GetFileSize(int hFile) override;
    void MakeFullPath(char* userBuf, const char* path, const char* rootPath) override;
    bool Delete(const char* szPath, bool bRecursive) override;
    bool DoDeleteFile(const char* srcFullPath) override;
    bool Move(const char* srcFullPath, const char* destFullPath, bool overwriteIfExists) override;
    bool RemoveDirectoryA(const char* szDirectoryPath, bool forceDelete) override;
    bool MakeSureDirectoryExist(const char* filename) override;
    void MakePathValid(char* fixedFullPath, const char* fullPath) override;
    void FindFiles(const char* fileName, ndVector<ndString>& fileList, bool giveFiles, bool giveDirectories,
                   bool recursive, int maximumSize, bool keepCase) override;
    void HandleDamageDisk(const char* szFilename, bool removableDevice) override;
    void ConvertPath(const char* szFilePathToConvert, char* szFilePathOut) override;
    bool GetFileAttributesA(const char* szFilename, uint32& fileAttributes) override;
    bool SetFileAttributesA(const char* szFilename, uint32 fileAttributes) override;
    bool ConvertFileTimeToSystemTime(uint64 fileTime, unsigned short& day, unsigned short& month, unsigned short& year,
                                     unsigned short& hour, unsigned short& minutes, unsigned short& seconds) override;
    void ReadError(int file) override;
    void DisableBadDisk(bool) override {}
    bool IsRemovableDevice(const char*) override { return false; }
    void Visit(IFileSystemVisitor& visitor, const char* pathWithFilter, bool visitFiles, bool visitDirectories,
               bool recursive) override;
};
FC4_SIZE(CNativeFileSystem, 8);
