#include "fc4_emit.h"
#undef FC4_EMIT
#define FC4_EMIT  // the headers' functions stay the game's own
#include "code/core/file/file.h"

// P0111 (B0055). 180014A50
// The length is the file's own claim. What is over maxSize is passed over, so that what follows is still read from its
// place.
bool IFile::ReadString(ndString& s, uint32 maxSize) {
    uint32 size;
    if (Read(&size, sizeof(size)) != sizeof(size))
        return false;
    uint32 kept = size < maxSize ? size : maxSize;
    char* buffer = (char*)__builtin_alloca((uint64)kept + 1);
    if (Read(buffer, kept) != kept)
        return false;
    buffer[kept] = 0;
    s = buffer;
    if (size > kept)
        Seek(size - kept, IFileSystem::ESeekMoveMode_Cur);
    return true;
}

// P0119 (B0061). 180005490 and 180005630
// A position behind the end reads nothing. The original counts what is left in 32 bits, which comes to nearly 4 GB.
uint32 CMemoryStreamFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    uint64 size = m_data.Size();
    uint64 left = m_offset < size ? size - m_offset : 0;
    if (nNumberOfBytesToRead > left)
        nNumberOfBytesToRead = (uint32)left;
    if (nNumberOfBytesToRead) {
        memcpy(lpBuffer, m_data.Begin() + m_offset, nNumberOfBytesToRead);
        m_offset += nNumberOfBytesToRead;
    }
    return nNumberOfBytesToRead;
}

uint32 CMemoryFile::Read(void* lpBuffer, uint32 nNumberOfBytesToRead) {
    return CMemoryStreamFile::Read(lpBuffer, nNumberOfBytesToRead);
}

// P0119 (B0060). 180002B30
// Whether the file is there already is asked for the place that SetFilePointer would go to: the distance is added to the end.
long long CPhysicalFile::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    uint64 target = lDistanceToMove;
    if (dwMoveMethod == IFileSystem::ESeekMoveMode_Cur)
        target += m_currentPos;
    else if (dwMoveMethod == IFileSystem::ESeekMoveMode_End)
        target += GetSize();
    if (target != m_currentPos)
        m_currentPos = m_fs->SetFilePointer(m_handle, lDistanceToMove, dwMoveMethod);
    return m_currentPos;
}

// P0119 (B0059). 180002D30
// Only a seek to the end leaves the writer known to be there. In the original it stayed "there" after any other, and the
// next seek to the end did nothing: what was written then went into the middle of the file.
long long CSequentialWriter::Seek(long long lDistanceToMove, IFileSystem::ESeekMoveMode dwMoveMethod) {
    if (lDistanceToMove == 0 && dwMoveMethod == IFileSystem::ESeekMoveMode_Cur)
        return m_filePointer;
    bool isEnd = lDistanceToMove == 0 && dwMoveMethod == IFileSystem::ESeekMoveMode_End;
    if (!isEnd || !m_fastWritingToEnd) {
        FlushBuffer();
        m_filePointer = m_file->Seek(lDistanceToMove, dwMoveMethod);
    }
    m_fastWritingToEnd = isEnd;
    return m_filePointer;
}
