// CFileManager (partial)
#pragma once
#include "code/core/basic/dynamictype.h"

class IFile;

class CFileManager : public CDynamicType {
public:
    virtual IFile* FileOpen(const char* path, int mode, bool ignoreMissing);  // our parameter names
    virtual void FileClose(IFile* file);
    virtual bool FileExists(const char* path);
    virtual uint64 FileGetTime(const char* path) const;

    static __forceinline CFileManager* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CFileManager* ms_instance;
};
