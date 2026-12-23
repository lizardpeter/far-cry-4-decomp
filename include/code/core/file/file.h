// IFile and CMemoryBufferFile (partial)
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/file/ifilesystem.h"

class IFile : public CDynamicType {
public:
    virtual uint32 Read(void* buffer, uint32 size);
    virtual uint32 Write(const void* buffer, uint32 size);
    virtual long long Seek(long long offset, IFileSystem::ESeekMoveMode mode);
    virtual uint64 GetSize();
    virtual bool SetEndOfFile();
    virtual uint32 ReadAt(uint64 position, void* buffer, uint32 size);
    virtual uint32 WriteAt(uint64 position, const void* buffer, uint32 size);
    virtual void Prefetch(uint64 position, int size);
    virtual long long GetCurrentPosition();
};

class CMemoryBufferFile : public IFile {
public:
    enum EAccessMode { ReadOnly = 1, WriteOnly = 2, ReadWrite = 3 };
    enum EOwnershipMode { DoesntOwnBuffer = 0, OwnsBuffer = 1 };

    CMemoryBufferFile(const void* buffer, uint64 size, EAccessMode access, EOwnershipMode ownership);
    ~CMemoryBufferFile();

private:
    char unk_8[0x30];
};
FC4_SIZE(CMemoryBufferFile, 0x38);
