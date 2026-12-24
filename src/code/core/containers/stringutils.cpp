#include "code/core/containers/stringutils.h"
#include "code/core/containers/vector.h"
#include "code/core/mem/memmng.h"
#include "code/core/strings/valuetostring.h"
#include "code/core/strings/valuetowstring.h"
#include "external/unicode/convertutf.h"

namespace ndStringUtils {

FC4_STATIC(const char*, g_HexLookupUpper) = "0123456789ABCDEF";
FC4_STATIC(const char*, g_HexLookupLower) = "0123456789abcdef";

// 180012170  code/core/containers/stringutils.cpp:16
void Wide2Char(ndString& resultString, const ndWString& wstr) {
    uint32 length = wstr.Length();
    uint32 size = length * 3 + 1;
    char* buffer = (char*)CMemMng::NMalloc(size, 0);
    memset(buffer, 0, size);
    const unsigned short* source = wstr.c_str();
    char* target = buffer;
    ConvertUTF16toUTF8(&source, source + length, &target, buffer + size, strictConversion);
    resultString = buffer;
    CMemMng::NFree(buffer);
}

// 180012220  code/core/containers/stringutils.cpp:51
void Char2Wide(ndWString& resultString, const ndString& str) { Char2Wide(resultString, str.c_str()); }

// 1800100E0  code/core/containers/stringutils.cpp:56
void Char2Wide(ndWString& resultString, const char* str) {
    uint32 length = (uint32)strlen(str);
    uint32 size = length + 1;
    unsigned short* buffer = (unsigned short*)CMemMng::NMalloc(size * sizeof(unsigned short), 0);
    memset(buffer, 0, size * sizeof(unsigned short));
    const char* source = str;
    unsigned short* target = buffer;
    ConvertUTF8toUTF16(&source, source + length, &target, buffer + size, strictConversion);
    resultString = buffer;
    CMemMng::NFree(buffer);
}

// 180006630  code/core/containers/stringutils.cpp:75
void Char2Wide(const ndString& str, unsigned short*& buffer) {
    uint32 length = str.Length();
    uint32 size = length + 1;
    buffer = (unsigned short*)CMemMng::NMalloc(size * sizeof(unsigned short), 0);
    memset(buffer, 0, size * sizeof(unsigned short));
    const char* source = str.c_str();
    unsigned short* target = buffer;
    ConvertUTF8toUTF16(&source, source + length, &target, buffer + size, strictConversion);
}

// 180012240  code/core/containers/stringutils.cpp:124  not terminated when the text fills the buffer
const ndString printf(const char* fmt, ...) {
    char buffer[0x1000];
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, fmt);
    _vsnprintf(buffer, sizeof(buffer), fmt, args);
    return ndString(buffer);
}

// 1800101B0  code/core/containers/stringutils.cpp:135  the same
const ndWString printf(const unsigned short* fmt, ...) {
    unsigned short buffer[0x1000];
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, fmt);
    _vsnwprintf(buffer, 0x1000, fmt, args);
    return ndWString(buffer);
}

// 180002030  code/core/containers/stringutils.cpp:161
bool IsDigit(const char* p, bool allowNegatives) {
    if (allowNegatives && p && *p == '-')
        p++;
    if (!p)
        return false;
    while (*p >= '0' && *p <= '9')
        p++;
    return *p == 0;
}

// 180010240  code/core/containers/stringutils.cpp:212
void Replace(ndString& source, const ndString& sub, const ndString& other) {
    uint64 position = 0;
    while ((position = source.Find(sub.c_str(), position)) != ndString::npos) {
        source.Replace(position, sub.Length(), other.c_str());
        position += other.Length();
    }
}

// 18000C450  code/core/containers/stringutils.cpp:281
void StripFileExtension(ndString& strFileName) {
    const char* p = strFileName.c_str() + strFileName.Length() - 1;
    for (const char* begin = strFileName.c_str(); p >= begin; p--) {
        if (*p == '/' || *p == '\\' || *p == ':')
            return;
        if (*p == '.') {
            strFileName.Resize(p - strFileName.c_str());
            return;
        }
    }
}

// 18000C4F0  code/core/containers/stringutils.cpp:305
void StripFullFileExtension(ndString& strFileName) {
    uint64 position = strFileName.Find('.');
    if (position != ndString::npos)
        strFileName.Resize(position);
}

// 1800122F0  code/core/containers/stringutils.cpp:316  keeps the last separator
void StripFileName(ndString& strFilePath) {
    uint64 slash = strFilePath.ReverseFind('/');
    uint64 position = strFilePath.ReverseFind('\\');
    if (slash != ndString::npos && (position == ndString::npos || slash > position))
        position = slash;
    if (position == ndString::npos)
        strFilePath.Clear();
    else
        strFilePath = strFilePath.Substr(0, position + 1);
}

// 180002070  code/core/containers/stringutils.cpp:364
const char* FindExtension(const char* szFileName) {
    const char* end = szFileName + strlen(szFileName);
    for (const char* p = end - 1; p >= szFileName; p--) {
        if (*p == '.')
            return p + 1;
    }
    return end;
}

// 1800020C0  code/core/containers/stringutils.cpp:385  a dot that begins the string doesn't count
const char* FindFullExtension(const char* szFileName) {
    int length = (int)strlen(szFileName);
    if (!szFileName || length == 0)
        return szFileName;
    const char* end = szFileName + length;
    const char* dot = nullptr;
    for (const char* p = end - 1; p != szFileName; p--) {
        if (*p == '/' || *p == '\\')
            break;
        if (*p == '.')
            dot = p;
    }
    return dot ? dot + 1 : end;
}

// 18000E520  code/core/containers/stringutils.cpp:414
void ReplaceFullExtension(ndString& strFileName, const char* szNewExtension) {
    const char* extension = FindFullExtension(strFileName.c_str());
    if (extension && *extension) {
        strFileName.Replace(extension - strFileName.c_str(), strFileName.Length(), szNewExtension);
    } else {
        strFileName.Append(".");
        strFileName.Append(szNewExtension);
    }
}

// 180012430  code/core/containers/stringutils.cpp:434  no directories, no extension
void GetRawFileName(ndString& strFileName) {
    uint64 position = FindPathIndex(strFileName);
    if (position != ndString::npos)
        strFileName = strFileName.Substr(position + 1, strFileName.Length() - (position + 1));
    position = strFileName.Find('.');
    if (position != ndString::npos)
        strFileName.Resize(position);
}

// 18000E660  code/core/containers/stringutils.cpp:478  any last dot will do, a directory's too
void ReplaceExtension(ndString& strFileName, const char* szNewExtension) {
    uint64 position = strFileName.ReverseFind('.');
    if (position != ndString::npos) {
        strFileName.Replace(position + 1, strFileName.Length(), szNewExtension);
    } else {
        strFileName.Append(".");
        strFileName.Append(szNewExtension);
    }
}

// 180002130  code/core/containers/stringutils.cpp:534
void ReplaceExtension(char* szFileName, const char* szNewExtension) {
    if (const char* dot = strrchr(szFileName, '.')) {
        strcpy(const_cast<char*>(dot) + 1, szNewExtension);
    } else {
        strcat(szFileName, ".");
        strcat(szFileName, szNewExtension);
    }
}

// 1800021C0  code/core/containers/stringutils.cpp:556
const char* FindFileNameInPath(const char* szFilePath) {
    for (const char* p = szFilePath + strlen(szFilePath) - 1; p >= szFilePath; p--) {
        if (*p == '\\' || *p == '/')
            return p + 1;
    }
    return szFilePath;
}

static __forceinline bool IsWildcard(char c) { return c == '*' || c == '?'; }

// 180002210  code/core/containers/stringutils.cpp:565  `?` is one character or none, `*` any number
bool MatchWildcard(const char* szString, const char* szWildcard, bool caseSensitive) {
    for (; *szWildcard && !IsWildcard(*szWildcard); szWildcard++, szString++) {
        if (*szString != *szWildcard && (caseSensitive || ::tolower(*szWildcard) != ::tolower(*szString)))
            return false;
    }
    if (*szString == 0) {
        while (*szWildcard) {
            if (!IsWildcard(*szWildcard))
                return false;
            szWildcard++;
        }
        return true;
    }
    if (*szWildcard == '?') {
        return MatchWildcard(szString + 1, szWildcard + 1, caseSensitive) ||
               MatchWildcard(szString, szWildcard + 1, caseSensitive);
    }
    if (*szWildcard == '*') {
        while (IsWildcard(*szWildcard))
            szWildcard++;
        if (*szWildcard == 0)
            return true;
        for (; *szString; szString++) {
            if (MatchWildcard(szString, szWildcard, caseSensitive))
                return true;
        }
    }
    return false;
}

static __forceinline void FormatAsHex32(char* outputBuffer, uint32 value, const char* digits) {
    for (int i = 0; i < 8; i++)
        outputBuffer[i] = digits[(value >> (28 - 4 * i)) & 0xF];
    outputBuffer[8] = 0;
}

// 180002340  code/core/containers/stringutils.cpp:691
void FormatAsHex32Upper(char* outputBuffer, uint32 value) { FormatAsHex32(outputBuffer, value, g_HexLookupUpper); }

// 1800023D0  code/core/containers/stringutils.cpp:705
void FormatAsHex32Lower(char* outputBuffer, uint32 value) { FormatAsHex32(outputBuffer, value, g_HexLookupLower); }

// The functions below are inline ones, from headers.

// 180077AF0  code/core/containers/string.h:344
ndString Wide2Char(const unsigned short* wstr) {
    ndString result;
    Wide2Char(result, ndWString(wstr));
    return result;
}

// 180159670  code/core/containers/stringutils.h:27
ndString tolower(const ndString& str) {
    ndString result(str);
    for (ndString::Container::Iterator i = result.m_container.Begin(); i.m_ptr != result.m_container.End().m_ptr;
         i.m_ptr++)
        *i.m_ptr = (char)::tolower(*i.m_ptr);
    return result;
}

// 18192B620  code/core/containers/stringutils.h:34
ndWString tolower(const ndWString& str) {
    ndWString result(str);
    for (ndWString::Container::Iterator i = result.m_container.Begin(); i.m_ptr != result.m_container.End().m_ptr;
         i.m_ptr++)
        *i.m_ptr = towlower(*i.m_ptr);
    return result;
}

// 18016CFD0  code/core/containers/stringutils.h:42
ndString toupper(const ndString& str) {
    ndString result(str);
    for (ndString::Container::Iterator i = result.m_container.Begin(); i.m_ptr != result.m_container.End().m_ptr;
         i.m_ptr++)
        *i.m_ptr = (char)::toupper(*i.m_ptr);
    return result;
}

// 180F3F7A0  code/core/containers/stringutils.h
ndWString toupper(const ndWString& str) {
    ndWString result(str);
    for (ndWString::Container::Iterator i = result.m_container.Begin(); i.m_ptr != result.m_container.End().m_ptr;
         i.m_ptr++)
        *i.m_ptr = towupper(*i.m_ptr);
    return result;
}

// 18011FD50  code/core/containers/stringutils.h:58
const char* stristr(const char* szString, const char* szSubstring) {
    int length = (int)strlen(szString);
    int subLength = (int)strlen(szSubstring);
    for (int i = 0; i <= length - subLength; i++) {
        if (_strnicmp(szString + i, szSubstring, subLength) == 0)
            return szString + i;
    }
    return nullptr;
}

// 181301530  code/core/containers/stringutils.h:106
template <class T> bool ReplaceTag(ndString& sourceStr, const ndString& tag, T value) {
    uint64 position = sourceStr.Find(tag.c_str(), 0);
    if (position == ndString::npos)
        return false;
    sourceStr.Replace(position, tag.Length(), ToString(value).c_str());
    return true;
}
template bool ReplaceTag(ndString&, const ndString&, const char*);

// code/core/containers/stringutils.h:119
template <class T> bool ReplaceTag(ndWString& sourceStr, const ndWString& tag, T value) {
    uint64 position = sourceStr.Find(tag.c_str(), 0);
    if (position == ndWString::npos)
        return false;
    sourceStr.Replace(position, tag.Length(), ToWString(value).c_str());
    return true;
}
template bool ReplaceTag(ndWString&, const ndWString&, const unsigned short*);  // 18077C290
template bool ReplaceTag(ndWString&, const ndWString&, ndWString);              // 180E27130
template bool ReplaceTag(ndWString&, const ndWString&, ndString);               // 180FB7BE0
template bool ReplaceTag(ndWString&, const ndWString&, unsigned short);         // 180FC22C0  its number, not the character

// 180007DC0  code/core/containers/stringutils.h:263
uint64 FindPathIndex(const ndString& strFileName) {
    uint64 position = strFileName.ReverseFind('\\');
    if (position == ndString::npos)
        position = strFileName.ReverseFind('/');
    return position;
}

// 1800D07D0  code/core/containers/stringutils.h:289  nGeneration levels up, or to the drive's colon
template <class StringType> StringType GetParentDirectory(const StringType& strFilePath, int nGeneration) {
    const char* begin = strFilePath.c_str();
    for (const char* p = begin + strFilePath.Size() - 2; p >= begin; p--) {
        if (*p == ':')
            return StringType(begin, p - begin);
        if ((*p == '/' || *p == '\\') && --nGeneration == 0)
            return StringType(begin, p - begin);
    }
    return StringType();
}
template ndString GetParentDirectory(const ndString&, int);

// code/core/containers/stringutils.h:135
template <class ContainerType>
void SplitIntoArray(const typename ContainerType::value_type& source, const typename ContainerType::value_type& separator,
                    ContainerType& array) {
    typename ContainerType::value_type rest(source);
    long position = rest.m_container.Find(separator.m_container.CStr(), 0);
    uint64 separatorLength = separator.m_container.Length();
    while (position != -1) {
        array.PushBack(rest.Substr(0, position));
        rest = rest.Substr(position + separatorLength, ContainerType::value_type::npos);
        position = rest.m_container.Find(separator.m_container.CStr(), 0);
    }
    if (!rest.m_container.Empty())
        array.PushBack(rest);
}
template void SplitIntoArray(const ndString&, const ndString&, ndVector<ndString>&);     // 1800107A0
template void SplitIntoArray(const ndWString&, const ndWString&, ndVector<ndWString>&);  // 1807B6F80
}  // namespace ndStringUtils
