#include "code/core/file/file.h"
#include "code/core/file/archive.h"
#include "code/core/file/filemanager.h"
#include "external/gear/compression/compressioninterface.h"
#include "external/microsoft/algorithm.h"
#include "external/zlib/zlib.h"

static __forceinline uint64 Min(uint64 a, uint64 b) { return b < a ? b : a; }
static __forceinline uint64 Max(uint64 a, uint64 b) { return a < b ? b : a; }

// 180014A50  code/core/file/file.cpp:14
bool IFile::ReadString(ndString& s, uint32 maxSize) {
    uint32 size;
    if (Read(&size, sizeof(size)) != sizeof(size))
        return false;
    // The buffer is maxSize long, but the length in the file isn't held to it.
    char* buffer = (char*)__builtin_alloca((uint64)(maxSize + 1));
    if (maxSize < sizeof(size))
        size = maxSize;
    if (Read(buffer, size) != size)
        return false;
    buffer[size] = 0;
    s = buffer;
    return true;
}

// 180006D20  code/core/file/file.cpp:41
CPhysicalFile::CPhysicalFile(int handle, bool isRemovableDevice, IFileSystem* fs)
    : m_handle(handle), m_currentPos(0), m_size(~0ull), m_fs(fs ? fs : IFileSystem::GetInstance()),
      m_isRemovableDevice(isRemovableDevice) {}

// 180002980  code/core/file/file.cpp:64
uint32 CPhysicalFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    uint32 read = 0;
    if (!m_fs->ReadFile(m_handle, lpBuffer, nNumberOfBytesToRead, &read))
        m_fs->ReadError(m_handle);
    m_currentPos += read;
    return read;
}

// 1800029E0  code/core/file/file.cpp:86
uint32 CPhysicalFile::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    uint32 written = 0;
    m_fs->WriteFile(m_handle, lpBuffer, nNumberOfBytesToWrite, &written);
    m_currentPos += written;
    if (m_currentPos > m_size)
        m_size = m_currentPos;
    return written;
}

// 180002A30  code/core/file/file.cpp:96
uint32 CPhysicalFile::ReadAt(uint64 offset, void* lpBuffer, uint32 nNumberOfBytesToRead) {
    if (m_currentPos == offset)
        return Read(lpBuffer, nNumberOfBytesToRead);
    uint32 read = 0;
    if (!m_fs->ReadFileAt(offset, m_handle, lpBuffer, nNumberOfBytesToRead, &read))
        m_fs->ReadError(m_handle);
    if (offset != ~0ull)
        m_currentPos = offset;
    m_currentPos += read;
    return read;
}

// 180002AC0  code/core/file/file.cpp:125
uint32 CPhysicalFile::WriteAt(uint64 offset, const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    uint32 written = 0;
    m_fs->WriteFileAt(offset, m_handle, lpBuffer, nNumberOfBytesToWrite, &written);
    if (offset != ~0ull)
        m_currentPos = offset;
    m_currentPos += written;
    if (m_currentPos > m_size)
        m_size = m_currentPos;
    return written;
}

// 180002B30  code/core/file/file.cpp:137
long long CPhysicalFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        if (lDistanceToMove == 0)
            return m_currentPos;
        break;
    case IFileSystem::ESeekMoveMode_End: {
        // The distance is taken from the end here, but added to it by the file system.
        uint64 currentPos = m_currentPos;
        if (GetSize() - lDistanceToMove == currentPos)
            return currentPos;
        break;
    }
    case IFileSystem::ESeekMoveMode_Begin:
        if (m_currentPos == (uint64)lDistanceToMove)
            return m_currentPos;
        break;
    }
    m_currentPos = m_fs->SetFilePointer(m_handle, lDistanceToMove, dwMoveMethod);
    return m_currentPos;
}

// 180002BC0  code/core/file/file.cpp:159
uint64 CPhysicalFile::GetSize() {
    if (m_size == ~0ull)
        m_size = m_fs->GetFileSize(m_handle);
    return m_size;
}

// 180002C00  code/core/file/file.cpp:166
bool CPhysicalFile::SetEndOfFile() {
    if (!m_fs->SetEndOfFile(m_handle))
        return false;
    m_size = m_fs->GetFileSize(m_handle);
    m_currentPos = m_size;
    return true;
}

// 180002C50  code/core/file/file.cpp:182
void CPhysicalFile::Prefetch(uint64 offset, int size) {
    IFileSystem::GetInstance()->PrefetchContent(m_handle, offset, size);
}

// 18000B5A0  code/core/file/file.cpp:214
CMemoryStreamFile::CMemoryStreamFile() : m_offset(0) {}

// 1800098B0  code/core/file/file.cpp:218
CMemoryStreamFile::~CMemoryStreamFile() {}

// 18000DEE0  code/core/file/file.cpp:222
void CMemoryStreamFile::Reset() {
    m_data.Resize(0);
    m_offset = 0;
}

// 180005490  code/core/file/file.cpp:228
uint32 CMemoryStreamFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    if (m_offset + nNumberOfBytesToRead > m_data.Size())
        nNumberOfBytesToRead = m_data.Size() - (uint32)m_offset;
    if (nNumberOfBytesToRead) {
        memcpy(lpBuffer, m_data.Begin() + m_offset, nNumberOfBytesToRead);
        m_offset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

// 18000DF10  code/core/file/file.cpp:246
uint32 CMemoryStreamFile::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    uint64 end = m_offset + nNumberOfBytesToWrite;
    if (end > m_data.Size())
        m_data.Resize((uint32)end);
    if (nNumberOfBytesToWrite) {
        memcpy(m_data.Begin() + m_offset, lpBuffer, nNumberOfBytesToWrite);
        m_offset = end;
    }
    return nNumberOfBytesToWrite;
}

// 1800054F0  code/core/file/file.cpp:265
long long CMemoryStreamFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        m_offset += lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_End:
        m_offset = GetSize() + lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_Begin:
        m_offset = lDistanceToMove;
        break;
    }
    return m_offset;
}

// 180005560  code/core/file/file.cpp:308
CSequentialWriter::CSequentialWriter(IFile* file, uint32 bufferSize) : m_file(file) {
    m_filePointer = m_file->Seek(0, IFileSystem::ESeekMoveMode_End);
    m_bufferSize = bufferSize;
    m_buffer = CMemMng::NMalloc(bufferSize, 0);
    m_bufferUsed = 0;
    m_fastWritingToEnd = true;
}

// 1800055D0  code/core/file/file.cpp:317
CSequentialWriter::~CSequentialWriter() {
    FlushBuffer();
    CMemMng::NFree(m_buffer);
    delete m_file;
}

// 180002CA0  code/core/file/file.cpp:337
uint32 CSequentialWriter::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    m_filePointer += nNumberOfBytesToWrite;
    if (m_bufferUsed + nNumberOfBytesToWrite > m_bufferSize) {
        FlushBuffer();
        if (nNumberOfBytesToWrite > m_bufferSize) {
            m_file->Write(lpBuffer, nNumberOfBytesToWrite);
            return nNumberOfBytesToWrite;
        }
    }
    memcpy((char*)m_buffer + m_bufferUsed, lpBuffer, nNumberOfBytesToWrite);
    m_bufferUsed += nNumberOfBytesToWrite;
    return nNumberOfBytesToWrite;
}

// 180002D30  code/core/file/file.cpp:363
long long CSequentialWriter::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    if (lDistanceToMove == 0) {
        switch (dwMoveMethod) {
        case IFileSystem::ESeekMoveMode_Cur:
            return m_filePointer;
        case IFileSystem::ESeekMoveMode_End:
            if (!m_fastWritingToEnd) {
                FlushBuffer();
                m_filePointer = m_file->Seek(0, IFileSystem::ESeekMoveMode_End);
            }
            m_fastWritingToEnd = true;
            return m_filePointer;
        default:
            break;
        }
    }
    // m_fastWritingToEnd stays set here, so a seek to the end after this one does nothing.
    FlushBuffer();
    m_filePointer = m_file->Seek(lDistanceToMove, dwMoveMethod);
    return m_filePointer;
}

// 180002DE0  code/core/file/file.cpp:396
bool CSequentialWriter::SetEndOfFile() {
    FlushBuffer();
    return m_file->SetEndOfFile();
}

// 18000E000  code/core/file/file.cpp:519
CMemoryFile::CMemoryFile(IFile* file, IFileSystem::EOpenAccess access) : m_file(file), m_access(access) {
    if (m_access & (IFileSystem::EOpenAccess_Read | IFileSystem::EOpenAccess_WriteAppend)) {
        uint32 size = (uint32)m_file->GetSize();
        if (size) {
            m_data.Resize(size);
            m_file->Read(m_data.Begin(), size);
        }
    }
    if (!(m_access & (IFileSystem::EOpenAccess_Write | IFileSystem::EOpenAccess_WriteAppend))) {
        CFileManager::GetInstance()->FileClose(m_file);
        m_file = nullptr;
    }
}

// 1800098F0  code/core/file/file.cpp:543
CMemoryFile::~CMemoryFile() {
    if (m_file) {
        m_file->Seek(0, IFileSystem::ESeekMoveMode_Begin);
        m_file->Write(m_data.Begin(), m_data.Size());
        if (m_data.Size() < (uint32)m_file->GetSize())
            m_file->SetEndOfFile();
        CFileManager::GetInstance()->FileClose(m_file);
        m_file = nullptr;
    }
}

// 180005630  code/core/file/file.cpp:563
uint32 CMemoryFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    if (nNumberOfBytesToRead + m_offset > GetSize())
        nNumberOfBytesToRead = (uint32)(GetSize() - m_offset);
    if (nNumberOfBytesToRead) {
        memcpy(lpBuffer, m_data.Begin() + m_offset, nNumberOfBytesToRead);
        m_offset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

// 18000E0A0  code/core/file/file.cpp:583
uint32 CMemoryFile::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    if (m_access & IFileSystem::EOpenAccess_WriteAppend)
        m_offset = GetSize();
    uint64 end = m_offset + nNumberOfBytesToWrite;
    if (end > GetSize())
        m_data.Resize((uint32)end);
    if (nNumberOfBytesToWrite) {
        memcpy(m_data.Begin() + m_offset, lpBuffer, nNumberOfBytesToWrite);
        m_offset = end;
    }
    return nNumberOfBytesToWrite;
}

// 18000E130  code/core/file/file.cpp:610
bool CMemoryFile::SetEndOfFile() {
    if (!(m_access & IFileSystem::EOpenAccess_Write) || (m_access & IFileSystem::EOpenAccess_WriteAppend))
        return false;
    m_data.Resize((uint32)m_offset);
    return true;
}

// 180005700  code/core/file/file.cpp:649
CMemoryBufferFile::CMemoryBufferFile(const void* buffer, uint64 bufferSize, EAccessMode accessMode,
                                     EOwnershipMode ownershipMode)
    : m_buffer(buffer), m_bufferSize(bufferSize), m_size(accessMode == WriteOnly ? 0 : bufferSize), m_maxIncSize(0),
      m_offset(0), m_ownershipMode(ownershipMode == OwnsBuffer ? OwnershipExternal : OwnershipNone),
      m_accessMode(accessMode) {}

// 180005740  code/core/file/file.cpp:656
CMemoryBufferFile::~CMemoryBufferFile() {
    if (m_ownershipMode != OwnershipNone)
        CMemMng::NFree(const_cast<void*>(m_buffer));
}

// 180002E20  code/core/file/file.cpp:664
uint32 CMemoryBufferFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    if (!(m_accessMode & ReadOnly))
        return 0;
    if (nNumberOfBytesToRead + m_offset > GetSize())
        nNumberOfBytesToRead = (uint32)(GetSize() - m_offset);
    if (nNumberOfBytesToRead) {
        memcpy(lpBuffer, (const char*)m_buffer + m_offset, nNumberOfBytesToRead);
        m_offset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

// 180005790  code/core/file/file.cpp:688
uint32 CMemoryBufferFile::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    if (!(m_accessMode & WriteOnly))
        return 0;
    uint32 available = (uint32)m_bufferSize - (uint32)m_offset;
    if (available < nNumberOfBytesToWrite) {
        if (m_ownershipMode != OwnershipInternal)
            return 0;
        m_bufferSize += Min(m_bufferSize * 2, m_maxIncSize);
        m_buffer = CMemMng::NRealloc(const_cast<void*>(m_buffer), (uint32)m_bufferSize, 0);
        return Write(lpBuffer, nNumberOfBytesToWrite);
    }
    if (lpBuffer && nNumberOfBytesToWrite) {
        memcpy((char*)const_cast<void*>(m_buffer) + m_offset, lpBuffer, nNumberOfBytesToWrite);
        m_offset += nNumberOfBytesToWrite;
    }
    m_size = Max(m_size, m_offset);
    return nNumberOfBytesToWrite;
}

// 180005870  code/core/file/file.cpp:723
long long CMemoryBufferFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        m_offset += lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_End:
        m_offset = GetSize() + lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_Begin:
        m_offset = lDistanceToMove;
        break;
    }
    m_offset = Min(m_offset, GetSize());
    return m_offset;
}

// 1800058F0  code/core/file/file.cpp:827
uint32 CArchiveFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    if (nNumberOfBytesToRead - m_startOffset + m_currentOffset > GetSize())
        nNumberOfBytesToRead = (uint32)(GetSize() - (m_currentOffset - m_startOffset));
    if (nNumberOfBytesToRead) {
        nNumberOfBytesToRead = m_archive->Read(lpBuffer, m_currentOffset, nNumberOfBytesToRead);
        m_currentOffset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

// 180005970  code/core/file/file.cpp:854
long long CArchiveFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        m_currentOffset += lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_End:
        m_currentOffset = m_endOffset + lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_Begin:
        m_currentOffset = m_startOffset + lDistanceToMove;
        break;
    }
    m_currentOffset = Min(Max(m_startOffset, m_currentOffset), m_endOffset);
    return m_currentOffset - m_startOffset;
}

// 180002EC0  code/core/file/file.cpp:879
uint64 CArchiveFile::GetSize() { return m_endOffset - m_startOffset; }

// 1800059D0  code/core/file/file.cpp:891  The offset isn't moved to where the entry starts.
void CArchiveFile::Prefetch(uint64 offset, int size) { m_archive->GetFile()->Prefetch(offset, size); }

// 1800059E0  code/core/file/file.cpp:904
CFileFragment::CFileFragment(IFile* file, bool isFileOwner, uint64 startOffset, uint64 endOffset)
    : m_file(file), m_isFileOwner(isFileOwner), m_currentOffset(startOffset), m_startOffset(startOffset),
      m_endOffset(endOffset) {}

// 180002ED0  code/core/file/file.cpp:915
uint32 CFileFragment::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    m_file->Seek(m_currentOffset, IFileSystem::ESeekMoveMode_Begin);
    if (nNumberOfBytesToRead - m_startOffset + m_currentOffset > GetSize())
        nNumberOfBytesToRead = (uint32)(GetSize() - (m_currentOffset - m_startOffset));
    if (nNumberOfBytesToRead) {
        nNumberOfBytesToRead = m_file->Read(lpBuffer, nNumberOfBytesToRead);
        m_currentOffset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

// 180005A10  code/core/file/file.cpp:943
long long CFileFragment::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        m_currentOffset += lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_End:
        m_currentOffset = m_endOffset + lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_Begin:
        m_currentOffset = m_startOffset + lDistanceToMove;
        break;
    }
    m_currentOffset = Min(Max(m_startOffset, m_currentOffset), m_endOffset);
    m_file->Seek(m_currentOffset, IFileSystem::ESeekMoveMode_Begin);
    return m_currentOffset - m_startOffset;
}

// 180002F70  code/core/file/file.cpp:966
uint64 CFileFragment::GetSize() { return m_endOffset - m_startOffset; }

// 180005A90  code/core/file/file.cpp:985
CMemoryBufferFileFragment::CMemoryBufferFileFragment(CMemoryBufferFile* file, uint64 startOffset, uint64 endOffset)
    : CFileFragment(file, false, startOffset, endOffset), m_bufferFile(file) {}

// 180002F80  code/core/file/file.cpp:993
const char* CMemoryBufferFileFragment::GetData() {
    if (!m_bufferFile)
        return nullptr;
    return m_bufferFile->GetData() + m_currentOffset;
}

// 180014B10  code/core/file/file.cpp:1007
CCompressedFile::CCompressedFile(IFile* file, bool isFileOwner, bool isCompressing, uint32 blockSize)
    : m_source(file), m_isFileOwner(isFileOwner), m_fileStartOffset((uint32)file->GetCurrentPosition()),
      m_isCompressing(isCompressing), m_blockSize(blockSize), m_currentOffset(0) {
    m_dataBuffer = (unsigned char*)CMemMng::NMalloc(blockSize, 0);
    m_dataBufferIter = m_dataBuffer;
    m_dataBufferEnd = isCompressing ? m_dataBuffer + m_blockSize : m_dataBuffer;
    m_dataBlockIndex = -1;
    m_compBufferSize = m_blockSize * 11 / 10;
    m_compBuffer = (unsigned char*)CMemMng::NMalloc(m_compBufferSize, 0);
    if (isCompressing) {
        file->Seek(sizeof(uint32), IFileSystem::ESeekMoveMode_Cur);  // where the table's offset goes
    } else {
        uint32 blockTableOffset;
        file->Read(&blockTableOffset, sizeof(blockTableOffset));
        file->Seek(m_fileStartOffset + blockTableOffset, IFileSystem::ESeekMoveMode_Begin);
        ReadBlockTable();
    }
}

// 18000C860  code/core/file/file.cpp:1042
CCompressedFile::~CCompressedFile() {
    if (m_isCompressing) {
        WriteCurrentBlock();
        *m_blockTable.Append(1) =
            SCompressedBlockHeader(m_currentOffset, (uint32)m_source->GetCurrentPosition() - m_fileStartOffset);
        WriteBlockTable();
    }
    CMemMng::NFree(m_dataBuffer);
    CMemMng::NFree(m_compBuffer);
    if (m_isFileOwner)
        delete m_source;
}

// 1800103A0  code/core/file/file.cpp:1074
void CCompressedFile::ReadBlockTable() {
    uint32 count;
    m_source->Read(&count, sizeof(count));
    if (count >= 0x4000)
        return;
    m_blockTable.Resize(count);
    uint32 size = count * sizeof(SCompressedBlockHeader);
    if (m_source->Read(m_blockTable.Begin(), size) != size) {
        m_blockTable.ClearAndFree();
        return;
    }
    std::sort(m_blockTable.Begin(), m_blockTable.End());
}

// Inlined in the destructor.
void CCompressedFile::WriteBlockTable() {
    uint32 blockTableOffset = (uint32)m_source->GetCurrentPosition() - m_fileStartOffset;
    uint32 count = m_blockTable.Size();
    m_source->Write(&count, sizeof(count));
    m_source->Write(m_blockTable.Begin(), count * sizeof(SCompressedBlockHeader));
    long long end = m_source->GetCurrentPosition();
    m_source->Seek(m_fileStartOffset, IFileSystem::ESeekMoveMode_Begin);
    m_source->Write(&blockTableOffset, sizeof(blockTableOffset));
    m_source->Seek(end, IFileSystem::ESeekMoveMode_Begin);
}

// 180009A40  code/core/file/file.cpp:1110
int CCompressedFile::FindBlockFromUncompOffset(uint32 offset) {
    SCompressedBlockHeader* begin = m_blockTable.Begin();
    SCompressedBlockHeader* end = m_blockTable.End();
    SCompressedBlockHeader* it = std::upper_bound(begin, end, SCompressedBlockHeader(offset));
    if (it == begin || it == end)
        return -1;
    return (int)(it - begin) - 1;
}

// 18000B640  code/core/file/file.cpp:1119
uint32 CCompressedFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    unsigned char* out = (unsigned char*)lpBuffer;
    uint32 done = 0;
    while (done < nNumberOfBytesToRead) {
        if (m_dataBufferIter == m_dataBufferEnd && !ReadCurrentBlock())
            break;
        uint32 size = (uint32)Min(nNumberOfBytesToRead - done, (uint32)(m_dataBufferEnd - m_dataBufferIter));
        memcpy(out, m_dataBufferIter, size);
        m_dataBufferIter += size;
        m_currentOffset += size;
        done += size;
        out += size;
    }
    return done;
}

// 180009AB0  code/core/file/file.cpp:1148
bool CCompressedFile::ReadCurrentBlock() {
    int index = FindBlockFromUncompOffset(m_currentOffset);
    if (index < 0)
        return false;
    const SCompressedBlockHeader& block = m_blockTable[index];
    const SCompressedBlockHeader& next = m_blockTable[index + 1];
    if (m_currentOffset - block.GetUncompOffset() >= m_blockSize)
        return false;
    if (index != m_dataBlockIndex) {
        uint32 compSize = next.GetCompOffset() - block.GetCompOffset();
        uint32 uncompSize = next.GetUncompOffset() - block.GetUncompOffset();
        if (compSize > m_compBufferSize || uncompSize > m_blockSize)
            return false;
        m_source->Seek(m_fileStartOffset + block.GetCompOffset(), IFileSystem::ESeekMoveMode_Begin);
        if (m_source->Read(m_compBuffer, compSize) != compSize)
            return false;
        if (block.IsUsingZLib()) {
            z_stream stream;
            memset(&stream, 0, sizeof(stream));
            stream.next_in = m_compBuffer;
            stream.avail_in = compSize;
            stream.next_out = m_dataBuffer;
            stream.avail_out = uncompSize;
            inflateInit(&stream);
            inflate(&stream, Z_FINISH);  // the result isn't looked at
            inflateEnd(&stream);
        } else {
            Gear::LzoInflate lzo(false);
            lzo.FeedInputBuffer(m_compBuffer, compSize);
            lzo.FeedOutputBuffer(m_dataBuffer, uncompSize);
            if (lzo.Process() != 0 || lzo.GetOutputDataSize() != uncompSize)
                return false;
        }
        m_dataBlockIndex = index;
        m_dataBufferEnd = m_dataBuffer + uncompSize;
    }
    m_dataBufferIter = m_dataBuffer + (m_currentOffset - block.GetUncompOffset());
    return true;
}

// 18000CA70  code/core/file/file.cpp:1224
uint32 CCompressedFile::Write(const void* lpBuffer, uint32 nNumberOfBytesToWrite) {
    const unsigned char* in = (const unsigned char*)lpBuffer;
    uint32 done = 0;
    while (done < nNumberOfBytesToWrite) {
        if (m_dataBufferIter == m_dataBufferEnd && !WriteCurrentBlock())
            break;
        uint32 size = (uint32)Min(nNumberOfBytesToWrite - done, (uint32)(m_dataBufferEnd - m_dataBufferIter));
        memcpy(m_dataBufferIter, in, size);
        m_dataBufferIter += size;
        m_currentOffset += size;
        done += size;
        in += size;
    }
    return done;
}

// 18000B6F0  code/core/file/file.cpp:1251
bool CCompressedFile::WriteCurrentBlock() {
    uint32 uncompSize = (uint32)(m_dataBufferIter - m_dataBuffer);
    if (uncompSize) {
        SCompressedBlockHeader block(m_currentOffset - uncompSize,
                                     (uint32)m_source->GetCurrentPosition() - m_fileStartOffset);
        z_stream stream;
        memset(&stream, 0, sizeof(stream));
        stream.next_in = m_dataBuffer;
        stream.avail_in = uncompSize;
        stream.next_out = m_compBuffer;
        stream.avail_out = m_compBufferSize;
        deflateInit(&stream, Z_DEFAULT_COMPRESSION);
        deflate(&stream, Z_FINISH);
        deflateEnd(&stream);
        uint32 compSize = stream.total_out;
        if (m_source->Write(m_compBuffer, compSize) != compSize)
            return false;
        *m_blockTable.Append(1) = block;
        m_dataBufferIter = m_dataBuffer;
    }
    return true;
}

// 180009CB0  code/core/file/file.cpp:1296
long long CCompressedFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    if (m_isCompressing)
        return m_currentOffset;
    uint32 offset = m_currentOffset;
    switch (dwMoveMethod) {
    case IFileSystem::ESeekMoveMode_Cur:
        offset += (uint32)lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_End:
        offset = (uint32)GetSize() - (uint32)lDistanceToMove;
        break;
    case IFileSystem::ESeekMoveMode_Begin:
        offset = (uint32)lDistanceToMove;
        break;
    }
    offset = (uint32)Min(offset, (uint32)GetSize());
    int index = FindBlockFromUncompOffset(offset);
    if (index == -1)
        return m_currentOffset;
    if (index == m_dataBlockIndex) {
        uint32 offsetInBlock = offset - m_blockTable[index].GetUncompOffset();
        if (offsetInBlock >= m_blockSize)
            return m_currentOffset;
        m_dataBufferIter = m_dataBuffer + offsetInBlock;
    } else {
        m_dataBufferIter = m_dataBufferEnd;  // the block is read when it is needed
    }
    m_currentOffset = offset;
    return offset;
}

// 180006EF0  code/core/file/file.cpp:1351
uint64 CCompressedFile::GetSize() {
    if (!m_blockTable.Size())
        return 0;
    const SCompressedBlockHeader& last = m_blockTable.End()[-1];
    return m_isCompressing ? last.GetCompOffset() : last.GetUncompOffset();
}
