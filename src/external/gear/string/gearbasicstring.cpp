// Gear::GearBasicString as the engine instantiates it: the members its strings use out of line.
#include "code/core/containers/string.hpp"

namespace Gear {
namespace Str {
template uint32 StringLength(const char*);  // 181BFDE30
}

using String = GearBasicString<char, TagMarker<0>, ndStringBase<char>::StringAlloc>;
using WString = GearBasicString<unsigned short, TagMarker<0>, ndStringBase<unsigned short>::StringAlloc>;

template String::GearBasicString(const char*);
template String::GearBasicString(const char*, uint64);
template uint64 String::Length() const;
template void String::Reserve(uint64);
template void String::ToLower();
template void String::ToUpper();
template void String::Swap(String&);
template void String::Replace(uint64, uint64, const char*);
template uint32 String::Replace(char, char, uint64);
template void String::InsertFrom(const char*, uint64, uint64);
template void String::Append(char);
template long String::Compare(const String&) const;
template long String::Compare(uint64, uint64, const char*) const;
template void String::Resize(uint64, char);
template String& String::operator=(const String&);
template String& String::operator+=(const char*);
template const String& String::AssignFromCharType(const char*);
template const String& String::AssignFromCharType(const char*, uint64);
template bool String::operator==(const String&) const;
template bool String::operator!=(const char*) const;
template void String::Init(uint64, char);
template void String::Init(uint64, uint64, bool, char);
template void String::Duplicate(uint64, bool);
template void String::Acquire(const String&);
template long String::InternalStringCompare(const char*, uint64, const char*, uint64) const;
template const char* String::InternalStringFind(const char*, uint64, const char*) const;
template const char* String::InternalStringRFind(uint64, const char*, uint64) const;
template void String::InternalAppend(const char*, uint64);
template void String::InternalGrow(uint64);
template String::Iterator String::Begin();
template String::Iterator String::End();
template String& String::Erase(uint64, uint64);

template uint64 WString::Length() const;
template void WString::Reserve(uint64);
template void WString::ToLower();
template void WString::ToUpper();
template void WString::Swap(WString&);
template void WString::Replace(uint64, uint64, const unsigned short*);
template uint32 WString::Replace(unsigned short, unsigned short, uint64);
template void WString::InsertFrom(const unsigned short*, uint64, uint64);
template void WString::Append(unsigned short);
template long WString::Compare(uint64, uint64, const unsigned short*) const;
template void WString::Resize(uint64, unsigned short);
template const WString& WString::AssignFromCharType(const unsigned short*, uint64);
template bool WString::operator==(const WString&) const;
template bool WString::operator==(const unsigned short*) const;
template void WString::Init(uint64, unsigned short);
template void WString::Init(uint64, uint64, bool, unsigned short);
template void WString::Duplicate(uint64, bool);
template void WString::Acquire(const WString&);
template long WString::InternalStringCompare(const unsigned short*, uint64, const unsigned short*, uint64) const;
template const unsigned short* WString::InternalStringFind(const unsigned short*, uint64, const unsigned short*) const;
template void WString::InternalAppend(const unsigned short*, uint64);
template void WString::InternalGrow(uint64);
template void WString::Release(Data*&);  // 1800CC110
template WString::Iterator WString::Erase(Iterator&, Iterator&);
template WString& WString::Erase(uint64, uint64);

// The original has these in place only.
template WString::Iterator WString::Begin();
template WString::Iterator WString::End();
template WString& WString::operator=(const WString&);
}  // namespace Gear
