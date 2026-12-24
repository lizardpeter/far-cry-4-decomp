#include "code/core/file/archive.h"
#include "code/core/basic/byteswap.h"
#include "code/core/basic/decompress.h"
#include "code/core/containers/stringutils.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "external/microsoft/algorithm.h"

static const uint32 FAT_MAGIC = 0x46415432;  // our name; "2TAF" in the file
static const uint32 FAT_VERSION = 9;         // our name

struct FatLessThanCrc {
    __forceinline bool operator()(const CNomadArchive::CFatItem& item, uint64 crc) const { return item.m_crc < crc; }
};
struct NfoLessThanCrc {
    __forceinline bool operator()(const CNomadArchive::CNfoItem& item, uint64 crc) const { return item.m_crc < crc; }
};
struct SubFatCompare {  // SSubFat::Compare in the original
    __forceinline explicit SubFatCompare(const CPathID& id) : m_id(id) {}
    __forceinline bool operator()(const CNomadArchive::SSubFat& subFat) const { return subFat.m_id.m_value == m_id.m_value; }
    CPathID m_id;
};

// The consoles' archives are big-endian.
static __forceinline bool IsBigEndian(unsigned char targetPlatform) {  // our name
    return targetPlatform == TargetPlatform_PS3 || targetPlatform == TargetPlatform_Xenon;
}
static __forceinline void SwapFatItems(CNomadArchive::CFatItem* begin, CNomadArchive::CFatItem* end) {  // our name
    for (CNomadArchive::CFatItem* it = begin; it != end; ++it) {
        it->m_crc.split1 = SwapBytes(it->m_crc.split1);
        it->m_crc.split2 = SwapBytes(it->m_crc.split2);
        CNomadArchive::CFatItemSizeAndSeek& sizeAndSeek = it->m_packTypeSeekAndSize;
        sizeAndSeek.m_packAndType = SwapBytes(sizeAndSeek.m_packAndType);
        sizeAndSeek.m_seekAndSize.split1 = SwapBytes(sizeAndSeek.m_seekAndSize.split1);
        sizeAndSeek.m_seekAndSize.split2 = SwapBytes(sizeAndSeek.m_seekAndSize.split2);
    }
}

// 18000C6A0  code/core/file/archive.cpp:949
bool NfoLessThanSeekPos::operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const {
    CNomadArchive::CFatFileInfo lInfo;
    if (!m_archive->GetFileInfo(l.m_crc, lInfo))
        return false;
    CNomadArchive::CFatFileInfo rInfo;
    if (!m_archive->GetFileInfo(r.m_crc, rInfo))
        return false;
    return lInfo.GetSeekPosition() < rInfo.GetSeekPosition();
}

// 18000C760  code/core/file/archive.cpp:972
bool NfoGreaterThanSize::operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const {
    CNomadArchive::CFatFileInfo lInfo;
    if (!m_archive->GetFileInfo(l.m_crc, lInfo))
        return true;
    CNomadArchive::CFatFileInfo rInfo;
    if (!m_archive->GetFileInfo(r.m_crc, rInfo))
        return false;
    if (lInfo.GetSizeInArchive() == rInfo.GetSizeInArchive())
        return _stricmp(l.m_fileName.m_container.CStr(), r.m_fileName.m_container.CStr()) < 0;
    return lInfo.GetSizeInArchive() > rInfo.GetSizeInArchive();
}

// Inlined in the constructor. LZMA, LZO and zlib came one after the other on the older platforms.
bool CNomadArchive::IsSupportedVersion(const SFatHeader& header) {
    switch (header.m_targetPlatform) {
    case TargetPlatform_Xenon:
    case TargetPlatform_PS3:
        return header.m_compressionVersion >= 1 && header.m_compressionVersion <= 4;
    case TargetPlatform_PC:
        return header.m_compressionVersion <= 3;
    case TargetPlatform_Orbis:
    case TargetPlatform_Durango:
        return header.m_compressionVersion <= 1;
    default:
        return header.m_compressionVersion == 0;
    }
}

// 180012760  code/core/file/archive.cpp:1013
CNomadArchive::CNomadArchive(const char* archiveName, bool openForWrite, IFile* fat, IFile* dat, IFile* nfo)
    : m_datFile(nullptr), m_fatFile(nullptr), m_nfoFile(nullptr), m_archiveName(archiveName), m_archiveFileTime(0),
      m_isFileOwner(true), m_batchIsOn(false), m_readOnly(!openForWrite), m_fatHeader(), m_batch(nullptr),
      m_isMain(false) {
    m_datFile = dat;
    if (!m_readOnly) {
        m_fatFile = fat;
        m_nfoFile = nfo;
    }
    if (fat) {
        if (fat->GetSize()) {
            ReadFatHeader(fat, m_fatHeader, m_readOnly);
            if (!m_fatHeader.m_isUnsupportedFatVersion && IsSupportedVersion(m_fatHeader)) {
                ReadFat(fat, m_fat, m_freeBlocks, m_shadowList, m_fatHeader);
                if (!UseSubFat() && m_fatHeader.m_subFatCount) {
                    // The sub-indices aren't going to be loaded one by one: they join the main one.
                    for (uint32 i = 0; i < m_fatHeader.m_subFatCount; i++) {
                        ndVector<CFatItem> subFat;
                        ReadFatItems(fat, subFat, m_fatHeader.m_fatVersion, m_fatHeader.m_targetPlatform);
                        m_fat.Insert(m_fat.End(), (const CFatItem*)subFat.Begin(), (const CFatItem*)subFat.End());
                    }
                    std::sort(m_fat.Begin(), m_fat.End());
                }
            }
        }
        if (m_readOnly) {
            CFileManager::GetInstance()->FileClose(fat);
            m_fatFile = nullptr;
        }
    }
    std::sort(m_freeBlocks.Begin(), m_freeBlocks.End());
}

// 18000B2B0  code/core/file/archive.cpp:1139
CNomadArchive::~CNomadArchive() {
    if (m_isFileOwner) {
        if (m_fatFile)
            CFileManager::GetInstance()->FileClose(m_fatFile);
        if (m_nfoFile)
            CFileManager::GetInstance()->FileClose(m_nfoFile);
        if (m_datFile)
            CFileManager::GetInstance()->FileClose(m_datFile);
    }
    for (uint32 i = 0; i < m_subFats.Size(); i++)
        RemoveSubFat(m_subFats[i].m_id);  // each removal moves the next one to i, so this skips every other one
}

// 18000EA40  code/core/file/archive.cpp:1173
IFile* CNomadArchive::Decompress(IFile* compressedFile, uint32 uncompressedSize, uint32 compressionType) {
    uint64 compressedSize = compressedFile->GetSize();
    if (compressedSize > uncompressedSize)
        return nullptr;
    uint32 size = (uint32)compressedSize;
    CDecompressedArchiveFile* decompressedFile = new CDecompressedArchiveFile(uncompressedSize);
    char* data = const_cast<char*>(decompressedFile->GetData());
    char* source = data + ((uint64)uncompressedSize - size);
    if (compressedFile->Read(source, size) == size) {
        if (compressionType == CompressionType_LZMA) {
            if (LZMA_DecompressInPlace(data, uncompressedSize, source, size, nullptr, 0))
                return decompressedFile;
        } else if (compressionType == CompressionType_LZO) {
            if (LZO_DecompressInPlace(data, uncompressedSize, source, size))
                return decompressedFile;
        } else if (compressionType == CompressionType_ZLib) {
            if (EdgeZlib_DecompressInPlace(data, uncompressedSize, source, size))
                return decompressedFile;
        }
    }
    delete decompressedFile;
    return nullptr;
}

// 18000EB70  code/core/file/archive.cpp:1231
IFile* CNomadArchive::CreateIFileFor(uint64 seekPosition, const CFatItem& fatItem, bool bRawAccess) {
    const CFatItemSizeAndSeek& sizeAndSeek = fatItem.GetSizeAndSeek();
    CArchiveFile* archiveFile =
        new CArchiveFile(this, sizeAndSeek.GetUncompressedSize(), sizeAndSeek.GetCompressionType(), seekPosition,
                         seekPosition + sizeAndSeek.GetSizeInArchive());
    if (!sizeAndSeek.IsCompressed() || bRawAccess)
        return archiveFile;
    IFile* file = Decompress(archiveFile, sizeAndSeek.GetUncompressedSize(), sizeAndSeek.GetCompressionType());
    delete archiveFile;
    return file;
}

// 18000B3A0  code/core/file/archive.cpp:1318
bool CNomadArchive::FindFatItem(uint64 key, CFatItem& rFatItem) const {
    CFatItemSizeAndSeek sizeAndSeek;
    if (!FindFatItemSizeAndSeek(key, sizeAndSeek))
        return false;
    rFatItem = CFatItem(key, sizeAndSeek);
    return true;
}

// 180009670  code/core/file/archive.cpp:1331
bool CNomadArchive::FindFatItemNoSubfat(uint64 key, CFatItem& rFatItem) const {
    const CFatItem* end = m_fat.End();
    const CFatItem* it = std::lower_bound(m_fat.Begin(), end, key, FatLessThanCrc());
    if (it == end || it->m_crc != key)
        return false;
    rFatItem = *it;
    return true;
}

// 180009770  code/core/file/archive.cpp:1346
const CNomadArchive::CFatItem* CNomadArchive::FindSubFatItem(uint64 key) const {
    m_subFatSection.Lock();
    for (const SSubFat* subFat = m_subFats.Begin(); subFat != m_subFats.End(); ++subFat) {
        const CFatItem* end = subFat->m_fat + subFat->m_nbEntries;
        const CFatItem* it = std::lower_bound((const CFatItem*)subFat->m_fat, end, key, FatLessThanCrc());
        if (it != end && it->m_crc == key) {
            m_subFatSection.Unlock();
            return it;
        }
    }
    m_subFatSection.Unlock();
    return nullptr;
}

// 18000EF40  code/core/file/archive.cpp
IFile* CNomadArchive::FileOpen(const CPathID& resID) { return FileOpen(resID, false); }

// 18000F030  code/core/file/archive.cpp
IFile* CNomadArchive::FileOpenRaw(const CPathID& resID) { return FileOpen(resID, true); }

// 18000EC40  code/core/file/archive.cpp:1422
IFile* CNomadArchive::FileOpen(const CPathID& resID, bool bRawAccess) {
    CFatItem fatItem;
    if (!FindFatItem(resID.m_value, fatItem))
        return nullptr;
    return CreateIFileFor(fatItem.GetSizeAndSeek().GetSeekPosition(), fatItem, bRawAccess);
}

// 18000C840  code/core/file/archive.cpp:1465
bool CNomadArchive::FileExists(const CPathID& resID) {
    CFatItem fatItem;
    return FindFatItem(resID.m_value, fatItem);
}

// 18000B460  code/core/file/archive.cpp:1517
const char* CNomadArchive::GetFileName(uint64 crc) const {
    const CNfoItem* end = m_nfo.End();
    const CNfoItem* it = std::lower_bound(m_nfo.Begin(), end, crc, NfoLessThanCrc());
    if (it == end || it->m_crc != crc)
        return nullptr;
    return it->m_fileName.m_container.CStr();
}

// 180005240  code/core/file/archive.cpp:1535
uint32 CNomadArchive::Read(void* pBuffer, uint64 offset, uint32 numberOfBytesToRead) {
    m_criticalSection.Lock();
    uint32 read = m_datFile->ReadAt(offset, pBuffer, numberOfBytesToRead);
    m_criticalSection.Unlock();
    return read;
}

// 180012A40  code/core/file/archive.cpp:1699  Goes into the first free block that is large enough, or to the end of the .dat.
bool CNomadArchive::AddFileAndFileName(CPathID id, const char* idName, const char*, void* data,
                                       const CFatFileInfo& fileInfo, uint64 fileTime, bool overwrite) {
    CFatItem fatItem(id.m_value, fileInfo.m_fatItem.GetSizeAndSeek());
    fatItem.m_packTypeSeekAndSize.SetSeekPosition(m_datFile->Seek(0, IFileSystem::ESeekMoveMode_End));
    uint32 size = fatItem.GetSizeAndSeek().GetSizeInArchive();
    CFatItem* fatIt = std::lower_bound(m_fat.Begin(), m_fat.End(), id.m_value, FatLessThanCrc());
    if (fatIt != m_fat.End() && fatIt->m_crc == id.m_value) {
        // In the old one's place, when it fits.
        if (!overwrite || size > fatIt->GetSizeAndSeek().GetSizeInArchive())
            return false;
        CNfoItem* nfoIt = std::lower_bound(m_nfo.Begin(), m_nfo.End(), id.m_value, NfoLessThanCrc());
        nfoIt->m_fileTime = fileTime;
        uint32 oldSize = fatIt->GetSizeAndSeek().GetSizeInArchive();
        fatItem.m_packTypeSeekAndSize.SetSeekPosition(fatIt->GetSizeAndSeek().GetSeekPosition());
        *fatIt = fatItem;
        CFileManager::GetInstance()->AddFatCollisions(this, CPathID(fatIt->m_crc));
        m_datFile->Seek(fatIt->GetSizeAndSeek().GetSeekPosition(), IFileSystem::ESeekMoveMode_Begin);
        if (m_datFile->Write(data, size) != size)
            return false;
        if (oldSize != size) {
            CFreeItem& freeItem = *new (m_freeBlocks.Append(1)) CFreeItem();
            freeItem.m_seekPosition = fatIt->GetSizeAndSeek().GetSeekPosition() + size;
            freeItem.m_size = oldSize - size;
            std::sort(m_freeBlocks.Begin(), m_freeBlocks.End());
        }
        return true;
    }
    CNfoItem nfoItem;
    nfoItem.m_fileName = idName;  // the Xbox 360 build keeps the file name
    nfoItem.m_crc = id.m_value;
    nfoItem.m_fileTime = fileTime;
    CNfoItem* nfoIt = std::lower_bound(m_nfo.Begin(), m_nfo.End(), nfoItem.m_crc, NfoLessThanCrc());
    if (!DynamicCast<CSequentialWriter>(m_datFile)) {
        for (CFreeItem* it = m_freeBlocks.Begin(); it != m_freeBlocks.End(); ++it) {
            if (it->m_size < size)
                continue;
            fatItem.m_packTypeSeekAndSize.SetSeekPosition(it->m_seekPosition);
            m_datFile->Seek(it->m_seekPosition, IFileSystem::ESeekMoveMode_Begin);
            if (it->m_size == size) {
                m_freeBlocks.LessItemsCopy(it, 1);
            } else {
                it->m_seekPosition += size;
                it->m_size -= size;
            }
            break;
        }
    }
    CFileManager::GetInstance()->AddFatCollisions(this, CPathID(fatItem.m_crc));
    m_nfo.Insert(nfoIt, nfoItem);
    m_fat.Insert(fatIt, fatItem);
    return m_datFile->Write(data, size) == size;
}

// 180013200  code/core/file/archive.cpp:1820
bool CNomadArchive::AddFile(const char* fileName, void* data, const CFatFileInfo& fileInfo, uint64 fileTime) {
    CPathID id(fileName, CPathID::eNoExtensionFormat);
    return AddFileAndFileName(id, id.LogStr().m_container.CStr(), fileName, data, fileInfo, fileTime, false);
}

// 1800132C0  code/core/file/archive.cpp:1827
bool CNomadArchive::AddFileNotCompressed(const char* fileName, void* data, uint32 size, uint64 fileTime) {
    CFatFileInfo fileInfo;
    fileInfo.SetNotCompressed();
    fileInfo.SetSizeInArchive(size);
    return AddFile(fileName, data, fileInfo, fileTime);
}

// 180010310  code/core/file/archive.cpp:2035
void CNomadArchive::SaveFat(IFile* fatFile, const char*) {
    m_fatHeader.m_subFatFileCount = 0;
    m_fatHeader.m_subFatCount = 0;
    WriteFatHeader(fatFile);
    WriteFat(fatFile, m_fat, m_freeBlocks, m_shadowList);
    fatFile->SetEndOfFile();
}

// 180006B00  code/core/file/archive.cpp:2215
bool NfoLessThanExt::operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const {
    int order = _stricmp(ndStringUtils::FindExtension(l.m_fileName.m_container.CStr()),
                         ndStringUtils::FindExtension(r.m_fileName.m_container.CStr()));
    if (order == 0)
        order = _stricmp(l.m_fileName.m_container.CStr(), r.m_fileName.m_container.CStr());
    return order < 0;
}

// 18000B500  code/core/file/archive.cpp:2462
void CNomadArchive::AddSubFat(const CPathID& subFatId, void* data, uint32) {
    if (ms_disableSubFat)
        return;
    m_subFatSection.Lock();
    m_subFats.Insert(m_subFats.End(), SSubFat(subFatId));
    SSubFat& subFat = m_subFats.End()[-1];
    subFat.m_nbEntries = *(uint32*)data;
    subFat.m_fat = (CFatItem*)((uint32*)data + 1);
    m_subFatSection.Unlock();
}

// 180007F60  code/core/file/archive.cpp:2482  An id that isn't there removes whatever follows the last one.
void CNomadArchive::RemoveSubFat(const CPathID& subFatId) {
    if (ms_disableSubFat)
        return;
    m_subFatSection.Lock();
    m_subFats.LessItemsCopy(std::find_if(m_subFats.Begin(), m_subFats.End(), SubFatCompare(subFatId)), 1);
    m_subFatSection.Unlock();
}

// 180008010  code/core/file/archive.cpp:2495
void CNomadArchive::ReadFatHeader(IFile* fatFile, SFatHeader& rFatHeader, bool readOnly) const {
    memset(&rFatHeader, 0, sizeof(rFatHeader));
    uint32 magic = ~0u;
    uint32 version = ~0u;
    fatFile->Read(&magic, sizeof(magic));
    fatFile->Read(&version, sizeof(version));
    rFatHeader.m_fatVersion = version;
    if (version > FAT_VERSION || magic != FAT_MAGIC) {
        rFatHeader.m_isUnsupportedFatVersion = true;
        return;
    }
    if (version >= 3) {
        uint32 platformAndCompression;
        fatFile->Read(&platformAndCompression, sizeof(platformAndCompression));
        rFatHeader.m_targetPlatform = (unsigned char)platformAndCompression;
        rFatHeader.m_compressionVersion = platformAndCompression >> 8;
    }
    if (version >= 9) {
        uint32 subFatFileCount = 0;
        fatFile->Read(&subFatFileCount, sizeof(subFatFileCount));
        rFatHeader.m_subFatFileCount = subFatFileCount;
        uint32 subFatCount = 0;
        fatFile->Read(&subFatCount, sizeof(subFatCount));
        rFatHeader.m_subFatCount = subFatCount;
        rFatHeader.m_useSubFat = readOnly && subFatCount && !ms_disableSubFat;
    }
}

// 18000ECB0  code/core/file/archive.cpp:2541
void CNomadArchive::ReadFat(IFile* fatFile, ndVector<CFatItem>& fat, ndVector<CFreeItem>& freeBlocks,
                            ndVector<CShadowItem>& shadowList, const SFatHeader& rFatHeader) const {
    if (rFatHeader.m_fatVersion < 2 || rFatHeader.m_fatVersion > FAT_VERSION)
        return;
    ReadFatItems(fatFile, fat, rFatHeader.m_fatVersion, rFatHeader.m_targetPlatform);
    uint32 listCount = ~0u;
    fatFile->Read(&listCount, sizeof(listCount));
    shadowList.Resize(listCount);
    for (uint32 i = 0; i < listCount; i++)
        fatFile->Read(&shadowList[i], sizeof(CShadowItem));
    if (rFatHeader.m_fatVersion >= 7) {
        uint32 freeCount = 0;
        fatFile->Read(&freeCount, sizeof(freeCount));
        freeBlocks.Resize(freeCount);
        for (uint32 i = 0; i < freeCount; i++)
            fatFile->Read(&freeBlocks[i], sizeof(CFreeItem));
    }
}

// 18000D9F0  code/core/file/archive.cpp:2607
void CNomadArchive::ReadFatItems(IFile* fatFile, ndVector<CFatItem>& fat, uint32 fatVersion,
                                 unsigned char targetPlatform) const {
    uint32 count = ~0u;
    fatFile->Read(&count, sizeof(count));
    fat.Resize(count);
    if (fatVersion == 7) {
        struct {
            uint64 crc;
            uint32 packAndType;
            uint64 seekAndSize;
        } old;
        for (uint32 i = 0; i < count; i++) {
            CFatItem& item = fat[i];
            fatFile->Read(&old, sizeof(old));
            item = CFatItem(old.crc, old.packAndType, old.seekAndSize);
        }
    } else if (fatVersion == 5) {
        struct {
            uint32 crc;
            uint32 packAndType;
            uint64 seekAndSize;
        } old;
        for (uint32 i = 0; i < count; i++) {
            CFatItem& item = fat[i];
            fatFile->Read(&old, sizeof(old));
            item = CFatItem(old.crc, old.packAndType, old.seekAndSize);
        }
    } else if (fatVersion <= 4) {
        struct {
            uint32 crc;
            uint64 seekAndSize;
            uint32 packAndType;
        } old;
        for (uint32 i = 0; i < count; i++) {
            CFatItem& item = fat[i];
            fatFile->Read(&old, sizeof(old));
            item = CFatItem(old.crc, old.packAndType, old.seekAndSize);
        }
    } else if (fatVersion < 9) {
        for (uint32 i = 0; i < count; i++)
            fatFile->Read(&fat[i], sizeof(CFatItem));
    } else {
        fatFile->Read(fat.Begin(), count * sizeof(CFatItem));
        if (IsBigEndian(targetPlatform))
            SwapFatItems(fat.Begin(), fat.End());
    }
    if (targetPlatform == 0 || fatVersion < 4) {
        for (uint32 i = 0; i < fat.Size(); i++)
            fat[i].m_packTypeSeekAndSize.m_packAndType = 0;
    }
}

// 180008140  code/core/file/archive.cpp:2683
void CNomadArchive::WriteFatHeader(IFile* fatFile) {
    uint32 magic = FAT_MAGIC;
    uint32 version = FAT_VERSION;
    uint32 platformAndCompression = (m_fatHeader.m_compressionVersion << 8) | m_fatHeader.m_targetPlatform;
    uint32 subFatFileCount = m_fatHeader.m_subFatFileCount;
    uint32 subFatCount = m_fatHeader.m_subFatCount;
    fatFile->Write(&magic, sizeof(magic));
    fatFile->Write(&version, sizeof(version));
    fatFile->Write(&platformAndCompression, sizeof(platformAndCompression));
    fatFile->Write(&subFatFileCount, sizeof(subFatFileCount));
    fatFile->Write(&subFatCount, sizeof(subFatCount));
}

// 18000EE20  code/core/file/archive.cpp:2704
void CNomadArchive::WriteFat(IFile* fatFile, const ndVector<CFatItem>& fat, const ndVector<CFreeItem>& freeBlocks,
                             const ndVector<CShadowItem>& shadowList) {
    WriteFatItems(fatFile, fat);
    uint32 shadowCount = shadowList.Size();
    fatFile->Write(&shadowCount, sizeof(shadowCount));
    shadowCount = shadowList.Size();
    if (shadowCount)
        fatFile->Write(shadowList.Begin(), shadowCount * sizeof(CShadowItem));
    uint32 freeCount = freeBlocks.Size();
    fatFile->Write(&freeCount, sizeof(freeCount));
    freeCount = freeBlocks.Size();
    if (freeCount)
        fatFile->Write(freeBlocks.Begin(), freeCount * sizeof(CFreeItem));
}

// 18000DCC0  code/core/file/archive.cpp:2731
void CNomadArchive::WriteFatItems(IFile* fatFile, const ndVector<CFatItem>& fat) {
    uint32 count = fat.Size();
    fatFile->Write(&count, sizeof(count));
    count = fat.Size();
    if (!count)
        return;
    if (IsBigEndian(m_fatHeader.m_targetPlatform)) {
        ndVector<CFatItem> swapped(fat);
        SwapFatItems(swapped.Begin(), swapped.End());
        fatFile->Write(swapped.Begin(), count * sizeof(CFatItem));
    } else {
        fatFile->Write(fat.Begin(), count * sizeof(CFatItem));
    }
}
