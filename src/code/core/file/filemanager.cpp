#include "code/core/file/filemanager.h"
#include "code/core/containers/stringutils.h"
#include "code/core/file/file.h"
#include "code/core/file/path.h"

static const uint32 MAX_FILE_PATH_SIZE = 0x104;  // IFileSystem::MAX_FILE_PATH_SIZE in the original

// Inlined in ArchiveAdd and ArchiveClose, where the Xbox 360 Release build goes on to compare the archives.
void CFileManager::AddArchiveCollisions(CNomadArchive*) {
    ndVectorOnStack<CNomadArchive*, 32> archives;
    GetArchiveVector(archives);
}
void CFileManager::RemoveArchiveCollisions(CNomadArchive*) {
    ndVectorOnStack<CNomadArchive*, 32> archives;
    GetArchiveVector(archives);
}

// 18000CB50  code/core/file/filemanager.cpp:329
CNomadArchive* CFileManager::ArchiveAdd(CNomadArchive* archive, int priority) {
    m_archiveLock.Lock();
    SArchiveAssoc* it = m_archives.Begin();
    while (it != m_archives.End() && it->m_priority <= priority)
        ++it;
    AddArchiveCollisions(archive);
    m_archives.Insert(it, SArchiveAssoc(archive, priority));
    m_archiveLock.Unlock();
    return archive;
}

// 180014E20  code/core/file/filemanager.cpp:347
CNomadArchive* CFileManager::ArchiveOpen(const char* archiveName, int iOpenAccess, bool addToResolveList,
                                         CNomadArchive* reopenArchive, int priority, bool) {
    if (CNomadArchive* archive = GetArchive(archiveName))
        return archive;
    ndString fatName(archiveName);
    ndString datName(archiveName);
    ndString nfoName(archiveName);
    ndStringUtils::ReplaceExtension(fatName, "fat");
    ndStringUtils::ReplaceExtension(datName, "dat");
    ndStringUtils::ReplaceExtension(nfoName, "nfo");
    bool fatInMemory = !(iOpenAccess & IFileSystem::EOpenAccess_Write) &&
                       !(iOpenAccess & IFileSystem::OpenAccess_SequentialWrite);
    uint64 fileTime = FileGetTime(datName.m_container.CStr());
    IFile* fat = FileOpen(fatName.m_container.CStr(),
                          fatInMemory ? iOpenAccess | IFileSystem::OpenAccess_InMemory : iOpenAccess, false);
    if (!fat)
        return nullptr;
    IFile* dat = FileOpen(datName.m_container.CStr(), iOpenAccess, false);
    if (!dat) {
        FileClose(fat);
        return nullptr;
    }
    bool openForWrite = (iOpenAccess & (IFileSystem::EOpenAccess_Write | IFileSystem::EOpenAccess_WriteAppend |
                                        IFileSystem::OpenAccess_SequentialWrite)) != 0;
    CNomadArchive* archive;
    if (reopenArchive) {
        reopenArchive->~CNomadArchive();
        archive = new (reopenArchive) CNomadArchive(archiveName, openForWrite, fat, dat, nullptr);
    } else {
        archive = new CNomadArchive(archiveName, openForWrite, fat, dat, nullptr);
    }
    archive->SetArchiveFileTime(fileTime);
    if (addToResolveList && !reopenArchive)
        ArchiveAdd(archive, priority);
    return archive;
}

// 18000CCA0  code/core/file/filemanager.cpp:445
void CFileManager::ArchiveClose(CNomadArchive* archive) {
    m_archiveLock.Lock();
    for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
        if (it->m_archive == archive) {
            m_archives.LessItemsCopy(it, 1);
            break;
        }
    }
    RemoveArchiveCollisions(archive);
    delete archive;
    m_archiveLock.Unlock();
}

// 1800186D0  code/core/file/filemanager.cpp:464
IFile* CFileManager::FileOpen(const char* fileName, int iOpenAccess, bool bRawAccess) {
    if (bRawAccess || (iOpenAccess & IFileSystem::OpenAccess_UseRawFilePath)) {
        if (iOpenAccess & (IFileSystem::EOpenAccess_Write | IFileSystem::EOpenAccess_WriteAppend |
                           IFileSystem::OpenAccess_SequentialWrite))
            return nullptr;
        bRawAccess = true;
        iOpenAccess &= ~IFileSystem::OpenAccess_UseRawFilePath;
    }
    if (iOpenAccess & IFileSystem::OpenAccess_InMemory) {
        iOpenAccess &= ~IFileSystem::OpenAccess_InMemory;
        int fileAccess = iOpenAccess;
        if (fileAccess & IFileSystem::EOpenAccess_WriteAppend) {  // the whole file is read, then written
            fileAccess &= ~IFileSystem::EOpenAccess_WriteAppend;
            fileAccess |= IFileSystem::EOpenAccess_Read | IFileSystem::EOpenAccess_Write;
        }
        IFile* file = FileOpen(fileName, fileAccess, bRawAccess);
        if (file == DynamicCast<CMemoryStreamFile>(file))
            return file;
        return new CMemoryFile(file, (IFileSystem::EOpenAccess)iOpenAccess);
    }
    if (iOpenAccess & IFileSystem::EOpenAccess_NoSubFS)
        return FileOpenHandle(CPathID(fileName));
    if (iOpenAccess & IFileSystem::OpenAccess_SequentialWrite) {
        if (IFile* file = FileOpen(fileName, IFileSystem::EOpenAccess_Write, false))
            return new CSequentialWriter(file, 0x400000);
        return nullptr;
    }
    if (m_fileManagerOpenFileCallBack && !m_fileManagerOpenFileCallBack->FileOpen(fileName, iOpenAccess))
        return nullptr;

    char buffer[MAX_FILE_PATH_SIZE];
    bool isFullPath = IFileSystem::GetInstance()->isFullPath(fileName);
    if (!isFullPath) {
        m_archiveLock.Lock();
        if (m_archives.Size()) {
            // EOpenAccess_NoExtensionFormat becomes CPathID's
            CPathID resID(fileName, (CPathID::EFormat)(((uint32)iOpenAccess >> 13) & CPathID::eNoExtensionFormat));
            for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
                IFile* file = bRawAccess ? it->m_archive->FileOpenRaw(resID) : it->m_archive->FileOpen(resID);
                if (file) {
                    m_archiveLock.Unlock();
                    return file;
                }
            }
        }
        m_archiveLock.Unlock();
        if (iOpenAccess & IFileSystem::EOpenAccess_Write)
            strcpy(buffer, fileName);
        else
            MakeAbsoluteFromDataPath(fileName, buffer, -1);
        fileName = buffer;
    }
    int handle = IFileSystem::GetInstance()->OpenCreateFile(fileName, iOpenAccess);
    if (handle == -1)
        return nullptr;
    return new CPhysicalFile(handle, false, nullptr);
}

// 180010450  code/core/file/filemanager.cpp:617
IFile* CFileManager::FileOpen(const CPathID& resID, bool openInMemory, bool bRawAccess) {
    if (openInMemory) {
        IFile* file = FileOpen(resID, false, bRawAccess);
        if (file == DynamicCast<CMemoryStreamFile>(file))
            return file;
        return new CMemoryFile(file, IFileSystem::EOpenAccess_Read);
    }
    m_archiveLock.Lock();
    for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
        IFile* file = bRawAccess ? it->m_archive->FileOpenRaw(resID) : it->m_archive->FileOpen(resID);
        if (file) {
            m_archiveLock.Unlock();
            return file;
        }
    }
    m_archiveLock.Unlock();
    return nullptr;
}

// 180F8B9D0  code/core/file/filemanager.cpp:655
void CFileManager::FileClose(IFile* file) { delete file; }

// 18000CE50  code/core/file/filemanager.cpp:660
bool CFileManager::FileExists(const char* fileName) {
    if (IFileSystem::GetInstance()->isFullPath(fileName))
        return IFileSystem::GetInstance()->FileExist(fileName);
    m_archiveLock.Lock();
    if (m_archives.Size()) {
        CPathID resID(fileName);
        for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
            if (it->m_archive->FileExists(resID)) {
                m_archiveLock.Unlock();
                return true;
            }
        }
    }
    m_archiveLock.Unlock();
    if (!fileName || !*fileName)
        return false;
    char buffer[MAX_FILE_PATH_SIZE];
    MakeAbsoluteFromDataPath(fileName, buffer, MAX_FILE_PATH_SIZE);
    return IFileSystem::GetInstance()->FileExist(buffer);
}

// 1800082A0  code/core/file/filemanager.cpp:737
uint64 CFileManager::FileGetTime(const char* fileName) const {
    uint64 time = 0;
    if (IFileSystem::GetInstance()->isFullPath(fileName)) {
        IFileSystem::GetInstance()->GetFileTime(fileName, time);
    } else {
        char buffer[MAX_FILE_PATH_SIZE];
        MakeAbsoluteFromDataPath(fileName, buffer, -1);
        IFileSystem::GetInstance()->GetFileTime(buffer, time);
    }
    return time;
}

// 180008360  code/core/file/filemanager.cpp:794
uint64 CFileManager::FileGetSize(const char* fileName) {
    char buffer[MAX_FILE_PATH_SIZE];
    MakeAbsoluteFromDataPath(fileName, buffer, -1);
    IFileSystem::SFileInfo info;
    return IFileSystem::GetInstance()->GetFileInfo(buffer, info) ? info.fileSize : 0;
}

// 18000B8F0  code/core/file/filemanager.cpp:855
void CFileManager::GetArchiveVector(ndVector<CNomadArchive*>& rArchives) const {
    rArchives.Reserve(m_archives.Size());
    for (uint32 i = 0; i < m_archives.Size(); i++)
        *rArchives.Append(1) = m_archives[i].m_archive;
}

// 180008400  code/core/file/filemanager.cpp:865
CNomadArchive* CFileManager::GetArchive(const char* archiveName) {
    m_archiveLock.Lock();
    for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
        if (_stricmp(it->m_archive->GetArchiveName(), archiveName) == 0) {
            CNomadArchive* archive = it->m_archive;
            m_archiveLock.Unlock();
            return archive;
        }
    }
    m_archiveLock.Unlock();
    return nullptr;
}

// 180006F20  code/core/file/filemanager.cpp:882
void CFileManager::MakeAbsoluteFromDataPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const {
    if (!fileNameToConvert || !fileNameOut)
        return;
    if (outSize >= 0 && strlen(fileNameToConvert) > (uint64)outSize) {
        fileNameOut[0] = 0;
        return;
    }
    IFileSystem::GetInstance()->MakeFullPath(fileNameOut, fileNameToConvert,
                                             CNomadPath::GetInstance()->GetDataPath());
    IFileSystem::GetInstance()->ConvertPath(fileNameOut, fileNameOut);
}

// 180002FE0  code/core/file/filemanager.cpp:920
void CFileManager::MakeAbsoluteFromGenericDataPath(const char* fileNameToConvert, char* fileNameOut,
                                                   int outSize) const {
    if (!fileNameToConvert || !fileNameOut)
        return;
    if (outSize >= 0 && strlen(fileNameToConvert) > (uint64)outSize) {
        fileNameOut[0] = 0;
        return;
    }
    IFileSystem::GetInstance()->MakeFullPath(fileNameOut, fileNameToConvert,
                                             CNomadPath::GetInstance()->GetGenericDataPath());
    IFileSystem::GetInstance()->ConvertPath(fileNameOut, fileNameOut);
}

// 1800030D0  code/core/file/filemanager.cpp:953
void CFileManager::FormatPath(const char* fileNameToConvert, char* fileNameOut, int outSize) const {
    if (!fileNameToConvert || !fileNameOut)
        return;
    // A name of just outSize characters passes, and its terminator goes one past the end.
    if (outSize >= 0 && strlen(fileNameToConvert) > (uint64)outSize) {
        fileNameOut[0] = 0;
        return;
    }
    const char* in = fileNameToConvert;
    char* out = fileNameOut;
    if (*in == '\\') {  // a network path keeps its two backslashes; a single one at the start is dropped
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

// 1800031A0  code/core/file/filemanager.cpp:1008
const char* CFileManager::MakeRelativePath(const char* szFullPath, const char* szRootPath) const {
    if (szRootPath) {
        for (; *szRootPath; ++szRootPath, ++szFullPath) {
            if (tolower(*szRootPath) != tolower(*szFullPath))
                return nullptr;
        }
    }
    return szFullPath;
}

// 180015400  code/core/file/filemanager.cpp:1070
CPhysicalFile* CFileManager::FileOpenHandle(const CPathID& resID) {
    uint64 crc = resID.m_value;
    for (SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
        CNomadArchive::CFatFileInfo info;
        if (!it->m_archive->GetFileInfo(crc, info) || info.IsCompressed())
            continue;
        ndString path = ndStringUtils::printf("%s%s", CNomadPath::GetInstance()->GetDataPath(),
                                              it->m_archive->GetArchiveName());
        char buffer[MAX_FILE_PATH_SIZE];
        ms_instance->MakeAbsoluteFromDataPath(path.m_container.CStr(), buffer, -1);
        CPhysicalFile* file = new CPhysicalFile(
            IFileSystem::GetInstance()->OpenCreateFile(buffer, IFileSystem::EOpenAccess_Read), false, nullptr);
        file->Seek(info.GetSeekPosition(), IFileSystem::ESeekMoveMode_Begin);
        return file;
    }
    return nullptr;
}

// 18000BA10  code/core/file/filemanager.cpp:1172
bool CFileManager::FindArchiveAndFatInfo(const CPathID& key, const CNomadArchive*& archive,
                                         CNomadArchive::CFatItemSizeAndSeek& item) const {
    archive = nullptr;
    m_archiveLock.Lock();
    for (const SArchiveAssoc* it = m_archives.Begin(); it != m_archives.End(); ++it) {
        if (it->m_archive->FindFatItemSizeAndSeek(key.m_value, item)) {
            archive = it->m_archive;
            break;
        }
    }
    bool found = archive != nullptr;
    m_archiveLock.Unlock();
    return found;
}
