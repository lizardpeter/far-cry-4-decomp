#pragma once
#include "external/microsoft/win32.h"

namespace HID {
struct BaseGUID {
    uint32 Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
};

class GUID : public BaseGUID {
public:
    FC4_EXTERN_MEMBER const GUID Null;

    __forceinline GUID() {}
    __forceinline GUID(const _GUID& guid) { *this = reinterpret_cast<const GUID&>(guid); }
    void Setup(const char* string);
    __forceinline bool IsEqual(const GUID& other) const {
        const uint64* a = reinterpret_cast<const uint64*>(this);
        const uint64* b = reinterpret_cast<const uint64*>(&other);
        return a[0] == b[0] && a[1] == b[1];
    }
};
FC4_SIZE(GUID, 0x10);
}  // namespace HID
