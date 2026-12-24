// Gear's own strings, GearBasicString over its default allocator: an allocator, a flag and the block.
#pragma once
#include "external/gear/string/gearbasicstring.h"

namespace Gear {
class GearDefaultContainerInterface;

template <> class GearBasicString<char, TagMarker<0>, GearDefaultContainerInterface> {
public:
    __forceinline GearBasicString() : unk_0(nullptr), unk_8(true), m_string(nullptr) {}
    void Format(const char* format, ...);

    struct Data {  // as every GearBasicString's
        long refCount;
        uint64 size;
        uint64 capacity;
        char data[1];
    };

    void* unk_0;
    bool unk_8;
    Data* m_string;
};
using GearDefaultString = GearBasicString<char, TagMarker<0>, GearDefaultContainerInterface>;  // our name
FC4_SIZE(GearDefaultString, 0x18);
}  // namespace Gear
