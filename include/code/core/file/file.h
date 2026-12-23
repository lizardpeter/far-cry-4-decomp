// The file classes: IFile, and files on a device, in memory, inside an archive or another file, and compressed ones.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/file/ifilesystem.h"

class CNomadArchive;

class IFile : public CDynamicType {
    DECLARE_DYNAMIC_ROOT_TYPE(IFile)

    // Both return the number of bytes done.
    virtual uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) = 0;
    virtual uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) = 0;
    virtual long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) = 0;
    virtual uint64 GetSize() = 0;
    virtual bool SetEndOfFile() = 0;
    virtual uint32 ReadAt(uint64 offset, void* lpBuffer, uint32 nNumberOfBytesToRead) {  // line 29
        Seek(offset, IFileSystem::ESeekMoveMode_Begin);
        return Read(lpBuffer, nNumberOfBytesToRead);
    }
    virtual uint32 WriteAt(uint64 offset, const void* lpBuffer, uint32 nNumberOfBytesToWrite) {  // line 35
        Seek(offset, IFileSystem::ESeekMoveMode_Begin);
        return Write(lpBuffer, nNumberOfBytesToWrite);
    }
    virtual void Prefetch(uint64, int) {}

    // A string is its length in 32 bits, then its characters.
    uint32 WriteString(const ndString& s);
    bool ReadString(ndString& s, uint32 maxSize);

    virtual long long GetCurrentPosition() { return Seek(0, IFileSystem::ESeekMoveMode_Cur); }  // line 60
};
FC4_SIZE(IFile, 8);

// A file of the file system.
class CPhysicalFile : public IFile {
    DECLARE_DYNAMIC_TYPE(CPhysicalFile, IFile)

    CPhysicalFile(int handle, bool isRemovableDevice, IFileSystem* fs);  // null: the global one
    __forceinline ~CPhysicalFile() { m_fs->CloseFile(m_handle); }
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override;
    bool SetEndOfFile() override;
    void Prefetch(uint64 offset, int size) override;
    uint32 ReadAt(uint64 offset, void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 WriteAt(uint64 offset, const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;

protected:
    int m_handle;
    uint64 m_currentPos;
    uint64 m_size;  // ~0: not asked for yet
    IFileSystem* m_fs;
    bool m_isRemovableDevice;
};
FC4_SIZE(CPhysicalFile, 0x30);

// Buffers the writes to a file. Deletes the file with itself.
class CSequentialWriter : public IFile {
    DECLARE_DYNAMIC_TYPE(CSequentialWriter, IFile)

    CSequentialWriter(IFile* file, uint32 bufferSize);
    ~CSequentialWriter();
    uint32 Read(void*, uint32) override { return 0; }
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override { return m_filePointer; }
    bool SetEndOfFile() override;
    void Prefetch(uint64 offset, int size) override { m_file->Prefetch(offset, size); }

private:
    __forceinline void FlushBuffer() {
        m_file->Write(m_buffer, m_bufferUsed);
        m_bufferUsed = 0;
    }

    bool m_fastWritingToEnd;  // m_filePointer is known to be the end of the file
    IFile* m_file;
    uint64 m_filePointer;
    uint32 m_bufferUsed;
    uint32 m_bufferSize;
    void* m_buffer;
};
FC4_SIZE(CSequentialWriter, 0x30);

// A file in memory that grows as it is written.
class CMemoryStreamFile : public IFile {
    DECLARE_DYNAMIC_TYPE(CMemoryStreamFile, IFile)

    CMemoryStreamFile();
    ~CMemoryStreamFile();
    void Reset();
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override { return m_data.Size(); }
    bool SetEndOfFile() override { return false; }
    __forceinline const char* GetData() { return m_data.Begin(); }

protected:
    ndVector<char> m_data;  // an ndBigVector<char, NoLock>
    uint64 m_offset;
};
FC4_SIZE(CMemoryStreamFile, 0x20);

// Another file held in memory: read whole when opened, written back when closed.
class CMemoryFile : public CMemoryStreamFile {
    DECLARE_DYNAMIC_TYPE(CMemoryFile, CMemoryStreamFile)

    CMemoryFile(IFile* file, IFileSystem::EOpenAccess access);
    ~CMemoryFile();
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    bool SetEndOfFile() override;

private:
    IFile* m_file;  // null once closed, which a file opened for reading is at once
    IFileSystem::EOpenAccess m_access;
};
FC4_SIZE(CMemoryFile, 0x30);

// A caller's buffer as a file.
class CMemoryBufferFile : public IFile {
    DECLARE_DYNAMIC_TYPE(CMemoryBufferFile, IFile)

    enum EAccessMode { ReadOnly = 1, WriteOnly = 2, ReadWrite = 3 };
    enum EOwnershipMode { DoesntOwnBuffer = 0, OwnsBuffer = 1 };

    CMemoryBufferFile(const void* buffer, uint64 bufferSize, EAccessMode accessMode, EOwnershipMode ownershipMode);
    ~CMemoryBufferFile();
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override { return m_size; }
    bool SetEndOfFile() override { return false; }
    __forceinline const char* GetData() { return (const char*)m_buffer; }

private:
    enum EInternalOwnershipMode {
        OwnershipNone = 0,
        OwnershipExternal = 1,
        OwnershipInternal = 2,  // allocated here, and grown when it is full
    };

    const void* m_buffer;
    uint64 m_bufferSize;
    uint64 m_size;
    uint64 m_maxIncSize;
    uint64 m_offset;
    EInternalOwnershipMode m_ownershipMode;
    EAccessMode m_accessMode;
};
FC4_SIZE(CMemoryBufferFile, 0x38);

// What CNomadArchive::Decompress unpacks an entry into.
class CDecompressedArchiveFile : public CMemoryStreamFile {
    DECLARE_DYNAMIC_TYPE(CDecompressedArchiveFile, CMemoryStreamFile)

    __forceinline CDecompressedArchiveFile(uint32 size) { m_data.Resize(size); }
    uint32 Write(const void*, uint32) override { return 0; }
    bool SetEndOfFile() override { return false; }
};
FC4_SIZE(CDecompressedArchiveFile, 0x20);

// An entry of an archive, as it is stored. The offsets are in the .dat.
class CArchiveFile : public IFile {
    DECLARE_DYNAMIC_TYPE(CArchiveFile, IFile)

    __forceinline CArchiveFile(CNomadArchive* archive, uint32 uncompressedSize, uint32 compressionType,
                               uint64 startOffset, uint64 endOffset)
        : m_currentOffset(startOffset), m_startOffset(startOffset), m_endOffset(endOffset), m_archive(archive),
          m_uncompressedSize(uncompressedSize), m_compressionType(compressionType) {}
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void*, uint32) override { return 0; }
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override;
    bool SetEndOfFile() override { return false; }
    void Prefetch(uint64 offset, int size) override;
    __forceinline uint32 GetUncompressedSize() { return m_uncompressedSize; }
    __forceinline uint32 GetCompressionType() { return m_compressionType; }

private:
    uint64 m_currentOffset;
    uint64 m_startOffset;
    uint64 m_endOffset;
    CNomadArchive* m_archive;
    uint32 m_uncompressedSize;  // 0: stored as it is
    uint32 m_compressionType;
};
FC4_SIZE(CArchiveFile, 0x30);

// A part of another file.
class CFileFragment : public IFile {
    DECLARE_DYNAMIC_TYPE(CFileFragment, IFile)

    CFileFragment(IFile* file, bool isFileOwner, uint64 startOffset, uint64 endOffset);
    __forceinline ~CFileFragment() {
        if (m_isFileOwner)
            delete m_file;
    }
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void*, uint32) override { return 0; }
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override;
    bool SetEndOfFile() override { return false; }
    void Prefetch(uint64 offset, int size) override { m_file->Prefetch(offset, size); }

protected:
    IFile* m_file;
    bool m_isFileOwner;
    uint64 m_currentOffset;
    uint64 m_startOffset;
    uint64 m_endOffset;
};
FC4_SIZE(CFileFragment, 0x30);

class CMemoryBufferFileFragment : public CFileFragment {
    DECLARE_DYNAMIC_TYPE(CMemoryBufferFileFragment, CFileFragment)

    CMemoryBufferFileFragment(CMemoryBufferFile* file, uint64 startOffset, uint64 endOffset);
    const char* GetData();  // at the current offset

private:
    CMemoryBufferFile* m_bufferFile;
};
FC4_SIZE(CMemoryBufferFileFragment, 0x38);

// A file in independently compressed blocks (docs/archives.md), opened either to read or to write.
class CCompressedFile : public IFile {
    DECLARE_DYNAMIC_TYPE(CCompressedFile, IFile)

    struct SCompressedBlockHeader {
        __forceinline SCompressedBlockHeader() : m_uncompOffset(0), m_compOffset(0) {}
        __forceinline SCompressedBlockHeader(uint32 uncompOffset) : m_uncompOffset(uncompOffset), m_compOffset(0) {}
        __forceinline SCompressedBlockHeader(uint32 uncompOffset, uint32 compOffset)
            : m_uncompOffset(uncompOffset), m_compOffset(compOffset | 0x80000000) {}  // everything written uses zlib
        __forceinline bool operator<(const SCompressedBlockHeader& h) const { return m_uncompOffset < h.m_uncompOffset; }
        __forceinline uint32 GetUncompOffset() const { return m_uncompOffset; }
        __forceinline uint32 GetCompOffset() const { return m_compOffset & 0x7fffffff; }
        __forceinline bool IsUsingZLib() const { return (m_compOffset & 0x80000000) != 0; }

        uint32 m_uncompOffset;
        uint32 m_compOffset;  // from the file's start; the top bit says zlib, otherwise LZO
    };

    CCompressedFile(IFile* file, bool isFileOwner, bool isCompressing, uint32 blockSize);
    ~CCompressedFile();
    uint32 Read(void* lpBuffer, uint32 nNumberOfBytesToRead) override;
    uint32 Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) override;
    long long Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) override;
    uint64 GetSize() override;
    bool SetEndOfFile() override { return false; }
    void Prefetch(uint64 offset, int size) override { m_source->Prefetch(offset, size); }  // line 161

private:
    void ReadBlockTable();
    __forceinline void WriteBlockTable();
    int FindBlockFromUncompOffset(uint32 offset);
    bool ReadCurrentBlock();
    bool WriteCurrentBlock();

    IFile* m_source;
    bool m_isFileOwner;
    uint32 m_fileStartOffset;
    bool m_isCompressing;
    uint32 m_blockSize;
    uint32 m_currentOffset;
    ndVector<SCompressedBlockHeader> m_blockTable;  // sorted; the last entry is the end
    unsigned char* m_dataBuffer;
    unsigned char* m_dataBufferIter;
    unsigned char* m_dataBufferEnd;
    int m_dataBlockIndex;  // the block in m_dataBuffer, or -1
    unsigned char* m_compBuffer;
    uint32 m_compBufferSize;
};
FC4_SIZE(CCompressedFile, 0x68);

// The original has this inline, around ResizeInternal.
template <> __forceinline void ndVector<CCompressedFile::SCompressedBlockHeader>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, CCompressedFile::SCompressedBlockHeader());
}
