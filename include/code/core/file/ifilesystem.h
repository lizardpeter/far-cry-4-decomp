// IFileSystem (partial)
#pragma once
#include "fc4.h"

class IFileSystem {
public:
    enum EOpenAccess {  // the last two are our names
        EOpenAccess_Read = 1,
        EOpenAccess_Write = 2,
        EOpenAccess_WriteAppend = 4,
        OpenAccess_InMemory = 0x20,         // read whole
        OpenAccess_SequentialWrite = 0x40,  // buffered
    };
    enum ESeekMoveMode {
        ESeekMoveMode_Cur = 0,
        ESeekMoveMode_End = 1,
        ESeekMoveMode_Begin = 2,
    };
};
