#include "code/core/mem/memmng.h"

using OutOfMemCallBack = void (*)(unsigned int, const char*);

enum { kMaxOutOfMemCB = 4 };  // our name
FC4_STATIC(OutOfMemCallBack, aOutOfMemCB, [kMaxOutOfMemCB]);

// 18001D480  code/core/mem/memmngdebug.cpp:18
bool CMemMng::RegisterOutOfMemCallBack(OutOfMemCallBack pOOM, bool last) {
    if (last) {
        if (aOutOfMemCB[kMaxOutOfMemCB - 1])
            return false;
        aOutOfMemCB[kMaxOutOfMemCB - 1] = pOOM;
        return true;
    }
    for (uint32 i = 0; i < kMaxOutOfMemCB; i++) {
        if (aOutOfMemCB[i] == pOOM)
            return false;
    }
    for (uint32 i = 0; i < kMaxOutOfMemCB; i++) {
        if (!aOutOfMemCB[i]) {
            aOutOfMemCB[i] = pOOM;
            return true;
        }
    }
    return false;
}
