// What the HID library asks of the program that uses it. File name ours.
#pragma once
#include "external/microsoft/win32.h"

namespace HID {
class ClientInterface {
public:
    virtual ~ClientInterface();
    virtual bool DisplayAssertion(bool& ignoreAlways, const char* file, uint32 line, const char* condition,
                                  const char* title, const char* format, ...) = 0;
    virtual void* Alloc(uint64 size, const char* description, void* address) = 0;
    virtual void Free(void* address) = 0;
};
FC4_EXTERN ClientInterface* Client;

// A copy on the main heap, code/engineservices/input/hid/hidclientdefinitionsdunia.cpp.
WCHAR* DuplicateString(const WCHAR* string);
}  // namespace HID
