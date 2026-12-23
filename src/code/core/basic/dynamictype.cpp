#include "code/core/basic/dynamictype.h"

// 1800034C0  code/core/basic/dynamictype.cpp:5  aT1 followed by aT2, in a block of its own
char* GenerateString1(const char* aT1, const char* aT2) {
    char* string = (char*)CMemMng::NMalloc((uint32)(strlen(aT1) + strlen(aT2) + 1), 0);
    char* to = string;
    while ((*to = *aT1++))
        to++;
    while ((*to++ = *aT2++)) {
    }
    return string;
}
