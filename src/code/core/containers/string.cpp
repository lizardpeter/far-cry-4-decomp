// ndStringBase<char> and ndStringBase<unsigned short>: the members of code/core/containers/string.h and string.hpp that
// the original has out of line.
#include "code/core/containers/string.hpp"

template void* ndString::StringAlloc::StackAlloc(void*, uint64);
template bool ndString::StringAlloc::CanShare(void*, void*, void*);
template uint32 ndString::Length() const;
template uint32 ndString::Size() const;
template const char* ndString::c_str() const;
template bool ndString::Empty() const;
template void ndString::Append(const char*);
template void ndString::Clear();
template uint64 ndString::FindFirstNotOf(const char*, uint64) const;
template bool ndString::operator==(const char*) const;
template ndString::~ndStringBase();
template ndString ndString::Substr(uint64, uint64) const;
template const ndString ndString::operator+(const ndString&) const;
template const ndString ndString::operator+(const char*) const;
template ndString& ndString::operator=(const char*);
template ndString& ndString::operator=(const ndString&);

template uint32 ndWString::Length() const;
template uint32 ndWString::Size() const;
template const unsigned short* ndWString::c_str() const;
template ndWString::ndStringBase(const unsigned short*);
template ndWString::~ndStringBase();
template ndWString ndWString::Substr(uint64, uint64) const;
template const ndWString ndWString::operator+(const ndWString&) const;
template const ndWString ndWString::operator+(const unsigned short*) const;
template ndWString& ndWString::operator=(const unsigned short*);
template ndWString& ndWString::operator=(const ndWString&);

// The original has these in place only.
template bool ndWString::Empty() const;
template void ndWString::Append(const unsigned short*);
template void ndWString::Clear();
template uint64 ndWString::FindFirstNotOf(const unsigned short*, uint64) const;
template bool ndWString::operator==(const unsigned short*) const;
