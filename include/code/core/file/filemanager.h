// CFileManager: opens files by path or CPathID, from the archives first and then from the data directory.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/containers/vector.h"
#include "code/core/file/archive.h"
#include "code/core/strings/pathid.h"
#include "code/core/thread/critsection.h"

class CPhysicalFile;
class IFile;

struct IFileManagerOpenFileCallBack {
    virtual ~IFileManagerOpenFileCallBack();
    virtual bool FileOpen(const char* fileName, int iOpenAccess);  // false: the file may not be opened
};

class CFileManager : public CDynamicType {
    DECLARE_DYNAMIC_ROOT_TYPE(CFileManager)

    // iOpenAccess is made of IFileSystem::EOpenAccess. Raw access gives an archive's entry as it is stored.
    virtual IFile* FileOpen(const char* fileName, int iOpenAccess, bool bRawAccess);
    virtual void FileClose(IFile* file);
    virtual bool FileExists(const char* fileName);
    virtual uint64 FileGetTime(const char* fileName) const;

    static __forceinline CFileManager* GetInstance() { return ms_instance; }

    bool SetUpFileSystem(const char* cmdLine);
    IFile* FileOpen(const CPathID& resID, bool openInMemory, bool bRawAccess);
    CNomadArchive* ArchiveAdd(CNomadArchive* archive, int priority);  // a lower priority is searched first
    CNomadArchive* ArchiveOpen(const char* archiveName, int iOpenAccess, bool addToResolveList,
                               CNomadArchive* reopenArchive, int priority, bool useNFO);
    void ArchiveClose(CNomadArchive* archive);
    CPhysicalFile* FileOpenHandle(const CPathID& resID);
    uint64 FileGetSize(const char* fileName);
    // A path below the data directory to a full one. A negative size isn't checked.
    void MakeAbsoluteFromDataPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const;
    void MakeAbsoluteFromGenericDataPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const;
    // The form paths are hashed in: lower case, single backslashes.
    void FormatPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const;
    const char* MakeRelativePath(const char* szFullPath, const char* szRootPath) const;  // null when it isn't below it
    bool FindArchiveAndFatInfo(const CPathID& key, const CNomadArchive*& archive,
                               CNomadArchive::CFatItemSizeAndSeek& item) const;

protected:
    CFileManager(const char* cmdLine);
    ~CFileManager();

private:
    struct SArchiveAssoc {
        __forceinline SArchiveAssoc(CNomadArchive* archive, int priority) : m_priority(priority), m_archive(archive) {}

        int m_priority;
        CNomadArchive* m_archive;
    };

    friend class CNomadArchive;
    __forceinline void AddFatCollisions(CNomadArchive*, const CPathID&) {
        ndVectorOnStack<CNomadArchive*, 32> archives;
        GetArchiveVector(archives);
    }
    void GetArchiveVector(ndVector<CNomadArchive*>& rArchives) const;
    CNomadArchive* GetArchive(const char* archiveName);
    // What is left of the check for a file being in two archives.
    __forceinline void AddArchiveCollisions(CNomadArchive* archive);
    __forceinline void RemoveArchiveCollisions(CNomadArchive* archive);

    IFileManagerOpenFileCallBack* m_fileManagerOpenFileCallBack;
    ndVector<SArchiveAssoc> m_archives;  // in the order they are searched
    mutable CCritSection m_archiveLock;

protected:
    FC4_EXTERN_MEMBER CFileManager* ms_instance;

    friend class ndVector<SArchiveAssoc>;
    friend class CPathID;
};
FC4_SIZE(CFileManager, 0x50);

// The original has these inline.
template <> __forceinline CNomadArchive** ndVector<CNomadArchive*>::MoreItems(CNomadArchive** i, uint64 n) {
    return MoreItemsInline<CodeNative>(i, n);
}
template <>
__forceinline CFileManager::SArchiveAssoc* ndVector<CFileManager::SArchiveAssoc>::MoreItems(
    CFileManager::SArchiveAssoc* i, uint64 n) {
    return MoreItemsInline<CodeObject>(i, n);
}
