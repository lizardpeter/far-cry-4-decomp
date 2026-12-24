// CNomadArchive: a .dat file and its index, the .fat. docs/archives.md describes the format.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/mem/dunianew.h"
#include "code/core/strings/pathid.h"
#include "code/core/thread/critsection.h"

class IFile;

enum ETargetPlatform {  // the original's enum has no name
    TargetPlatform_PC = 1,
    TargetPlatform_Xenon = 2,
    TargetPlatform_PS3 = 3,
    TargetPlatform_Orbis = 4,
    TargetPlatform_Durango = 5,
};

// A 64-bit number aligned to 4, high half first.
struct Split64Bits {
    __forceinline Split64Bits() : split1(0), split2(0) {}
    __forceinline Split64Bits(uint64 v) : split1((uint32)(v >> 32)), split2((uint32)v) {}
    __forceinline operator uint64() const { return ((uint64)split1 << 32) | split2; }

    uint32 split1;
    uint32 split2;
};
FC4_SIZE(Split64Bits, 8);

class CNomadArchive {
public:
    enum { CompressionType_LZMA = 0, CompressionType_LZO = 1, CompressionType_ZLib = 2 };  // our names

    // Where an entry's bytes are: 12 bytes holding four fields.
    class CFatItemSizeAndSeek {
    public:
        static const uint32 SIZE_BITS = 30;
        static const uint32 TYPE_BITS = 2;
        static const uint32 SIZE_MASK = (1u << SIZE_BITS) - 1;  // our name

        __forceinline CFatItemSizeAndSeek() {}  // m_packAndType is left as it was
        __forceinline uint64 GetSeekPosition() const { return (uint64)m_seekAndSize >> SIZE_BITS; }
        __forceinline uint32 GetSizeInArchive() const { return m_seekAndSize.split2 & SIZE_MASK; }
        __forceinline uint32 GetUncompressedSize() const { return m_packAndType >> TYPE_BITS; }  // 0: not compressed
        __forceinline uint32 GetCompressionType() const { return m_packAndType & ((1u << TYPE_BITS) - 1); }
        __forceinline bool IsCompressed() const { return GetUncompressedSize() != 0; }
        __forceinline void SetSeekPosition(uint64 position) {  // the top 30 bits don't fit
            m_seekAndSize = ((uint64)m_seekAndSize & SIZE_MASK) | (position << SIZE_BITS);
        }

        uint32 m_packAndType;
        Split64Bits m_seekAndSize;
    };

    class CFatItem {
    public:
        __forceinline CFatItem() {}
        __forceinline CFatItem(uint64 crc, const CFatItemSizeAndSeek& sizeAndSeek)
            : m_crc(crc), m_packTypeSeekAndSize(sizeAndSeek) {}
        __forceinline CFatItem(uint64 crc, uint32 packAndType, uint64 seekAndSize) : m_crc(crc) {
            m_packTypeSeekAndSize.m_packAndType = packAndType;
            m_packTypeSeekAndSize.m_seekAndSize = seekAndSize;
        }
        __forceinline const CFatItemSizeAndSeek& GetSizeAndSeek() const { return m_packTypeSeekAndSize; }

        Split64Bits m_crc;  // the CPathID
        CFatItemSizeAndSeek m_packTypeSeekAndSize;
    };

    class CFatFileInfo {
    public:
        CFatItem m_fatItem;

        __forceinline uint64 GetSeekPosition() const { return m_fatItem.GetSizeAndSeek().GetSeekPosition(); }
        __forceinline uint32 GetSizeInArchive() const { return m_fatItem.GetSizeAndSeek().GetSizeInArchive(); }
        __forceinline bool IsCompressed() const { return m_fatItem.GetSizeAndSeek().IsCompressed(); }
        __forceinline void SetNotCompressed() { m_fatItem.m_packTypeSeekAndSize.m_packAndType = 0; }
        __forceinline void SetSizeInArchive(uint32 size) {
            m_fatItem.m_packTypeSeekAndSize.m_seekAndSize =
                (m_fatItem.m_packTypeSeekAndSize.m_seekAndSize & ~(uint64)CFatItemSizeAndSeek::SIZE_MASK) |
                (size & CFatItemSizeAndSeek::SIZE_MASK);
        }
    };

    struct CNfoItem {
        ndString m_fileName;
        uint64 m_crc;
        uint64 m_fileTime;
    };
    struct CFreeItem {
        __forceinline CFreeItem() : m_seekPosition(0), m_size(0) {}

        uint64 m_seekPosition;
        uint64 m_size;
    };
    struct CShadowItem {
        __forceinline CShadowItem() : m_position(0), m_crc(0) {}

        uint64 m_position;
        uint64 m_crc;
    };
    // Part of an archive's index that is loaded with a part of the world.
    struct SSubFat {
        __forceinline SSubFat(const CPathID& id) : m_id(id) {}

        CPathID m_id;
        CFatItem* m_fat;  // in the caller's data
        uint32 m_nbEntries;
    };
    struct SFatHeader {
        uint32 m_fatVersion;
        bool m_isUnsupportedFatVersion;
        unsigned char m_targetPlatform;
        uint32 m_compressionVersion;
        uint32 m_subFatFileCount;
        uint32 m_subFatCount;
        bool m_useSubFat;
    };

    CNomadArchive(const char* archiveName, bool openForWrite, IFile* fat, IFile* dat, IFile* nfo);
    ~CNomadArchive();
    DUNIA_NEW

    IFile* FileOpen(const CPathID& resID);
    IFile* FileOpenRaw(const CPathID& resID);  // as it is stored, even when compressed
    bool FileExists(const CPathID& resID);
    __forceinline IFile* GetFile() { return m_datFile; }
    __forceinline const char* GetArchiveName() const { return m_archiveName.m_container.CStr(); }
    __forceinline void SetArchiveFileTime(uint64 time) { m_archiveFileTime = time; }
    __forceinline bool UseSubFat() const { return m_fatHeader.m_useSubFat; }
    __forceinline bool GetFileInfo(uint64 crc, CFatFileInfo& info) const;
    const char* GetFileName(uint64 crc) const;  // null when it isn't known
    bool AddFile(const char* fileName, void* data, const CFatFileInfo& fileInfo, uint64 fileTime);
    bool AddFileNotCompressed(const char* fileName, void* data, uint32 size, uint64 fileTime);
    uint32 Read(void* pBuffer, uint64 offset, uint32 numberOfBytesToRead);
    void SaveFat(IFile* fatFile, const char* subfatConfigTag);
    void AddSubFat(const CPathID& subFatId, void* data, uint32 dataSize);
    void RemoveSubFat(const CPathID& subFatId);
    __forceinline bool FindFatItemSizeAndSeek(uint64 key, CFatItemSizeAndSeek& item) const;

protected:
    IFile* FileOpen(const CPathID& resID, bool bRawAccess);
    IFile* CreateIFileFor(uint64 seekPosition, const CFatItem& fatItem, bool bRawAccess);
    IFile* Decompress(IFile* compressedFile, uint32 uncompressedSize, uint32 compressionType);

private:
    bool AddFileAndFileName(CPathID id, const char* idName, const char* fileName, void* data,
                            const CFatFileInfo& fileInfo, uint64 fileTime, bool overwrite);
    bool FindFatItem(uint64 key, CFatItem& rFatItem) const;
    bool FindFatItemNoSubfat(uint64 key, CFatItem& rFatItem) const;
    const CFatItem* FindSubFatItem(uint64 key) const;
    static __forceinline bool IsSupportedVersion(const SFatHeader& header);
    void ReadFatHeader(IFile* fatFile, SFatHeader& rFatHeader, bool readOnly) const;
    void ReadFat(IFile* fatFile, ndVector<CFatItem>& fat, ndVector<CFreeItem>& freeBlocks,
                 ndVector<CShadowItem>& shadowList, const SFatHeader& rFatHeader) const;
    void ReadFatItems(IFile* fatFile, ndVector<CFatItem>& fat, uint32 fatVersion, unsigned char targetPlatform) const;
    void WriteFatHeader(IFile* fatFile);
    void WriteFat(IFile* fatFile, const ndVector<CFatItem>& fat, const ndVector<CFreeItem>& freeBlocks,
                  const ndVector<CShadowItem>& shadowList);
    void WriteFatItems(IFile* fatFile, const ndVector<CFatItem>& fat);

    ndVector<SSubFat> m_subFats;
    mutable CCritSection m_subFatSection;
    IFile* m_datFile;
    IFile* m_fatFile;
    IFile* m_nfoFile;
    ndString m_archiveName;
    ndVector<CFatItem> m_fat;  // sorted by m_crc
    ndVector<CNfoItem> m_nfo;  // sorted by m_crc
    ndVector<CFreeItem> m_freeBlocks;
    uint64 m_archiveFileTime;
    bool m_isFileOwner;
    bool m_batchIsOn;
    bool m_readOnly;
    SFatHeader m_fatHeader;
    void* m_batch;  // an ndSet<BatchInfo>
    mutable CCritSection m_criticalSection;
    ndVector<CShadowItem> m_shadowList;
    bool m_isMain;

    FC4_EXTERN_MEMBER bool ms_disableSubFat;
};
FC4_SIZE(CNomadArchive::CFatItem, 0x14);
FC4_SIZE(CNomadArchive::CNfoItem, 0x18);
FC4_SIZE(CNomadArchive::SSubFat, 0x18);
FC4_SIZE(CNomadArchive::SFatHeader, 0x18);
FC4_SIZE(CNomadArchive, 0x108);

// The original has these inline, around ResizeInternal.
template <> __forceinline void ndVector<CNomadArchive::CFreeItem>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, CNomadArchive::CFreeItem());
}
template <> __forceinline void ndVector<CNomadArchive::CShadowItem>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, CNomadArchive::CShadowItem());
}

bool CNomadArchive::FindFatItemSizeAndSeek(uint64 key, CFatItemSizeAndSeek& item) const {
    CFatItem fatItem;
    if (FindFatItemNoSubfat(key, fatItem)) {
        item = fatItem.GetSizeAndSeek();
        return true;
    }
    if (UseSubFat()) {
        if (const CFatItem* subFatItem = FindSubFatItem(key)) {
            item = subFatItem->GetSizeAndSeek();
            return true;
        }
    }
    return false;
}

bool CNomadArchive::GetFileInfo(uint64 crc, CFatFileInfo& info) const {
    return FindFatItem(CPathID(crc).m_value, info.m_fatItem);
}

// Orders for writing the list of an archive's files.
struct NfoLessThanSeekPos {
    const CNomadArchive* m_archive;  // our name
    bool operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const;
};
struct NfoGreaterThanSize {
    const CNomadArchive* m_archive;  // our name
    bool operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const;
};
struct NfoLessThanExt {
    bool operator()(const CNomadArchive::CNfoItem& l, const CNomadArchive::CNfoItem& r) const;
};
