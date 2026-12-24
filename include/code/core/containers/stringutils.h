// ndStringUtils: paths, extensions, conversions and other string helpers.
#pragma once
#include "code/core/containers/string.h"

namespace ndStringUtils {
// UTF-16 to UTF-8 and back. The one with a buffer allocates it for the caller.
void Wide2Char(ndString& resultString, const ndWString& wstr);
void Char2Wide(ndWString& resultString, const ndString& str);
void Char2Wide(ndWString& resultString, const char* str);
void Char2Wide(const ndString& str, unsigned short*& buffer);
ndString Wide2Char(const unsigned short* wstr);

const ndString printf(const char* fmt, ...);
const ndWString printf(const unsigned short* fmt, ...);

bool IsDigit(const char* p, bool allowNegatives);  // a whole number: the empty string too
void Replace(ndString& source, const ndString& sub, const ndString& other);

void StripFileExtension(ndString& strFileName);
void StripFullFileExtension(ndString& strFileName);
void StripFileName(ndString& strFilePath);
const char* FindExtension(const char* szFileName);  // what follows the last dot, or the end
const char* FindFullExtension(const char* szFileName);  // what follows the file name's first dot, or the end
void ReplaceFullExtension(ndString& strFileName, const char* szNewExtension);
void GetRawFileName(ndString& strFileName);
void ReplaceExtension(ndString& strFileName, const char* szNewExtension);
void ReplaceExtension(char* szFileName, const char* szNewExtension);
const char* FindFileNameInPath(const char* szFilePath);
bool MatchWildcard(const char* szString, const char* szWildcard, bool caseSensitive);

void FormatAsHex32Upper(char* outputBuffer, uint32 value);
void FormatAsHex32Lower(char* outputBuffer, uint32 value);

ndString tolower(const ndString& str);
ndWString tolower(const ndWString& str);
ndString toupper(const ndString& str);
ndWString toupper(const ndWString& str);
const char* stristr(const char* szString, const char* szSubstring);
uint64 FindPathIndex(const ndString& strFileName);  // of the last backslash; without one, of the last slash
template <class StringType> StringType GetParentDirectory(const StringType& strFilePath, int nGeneration);
// Replaces the first `tag` by the value as text. False when there is none.
template <class T> bool ReplaceTag(ndString& sourceStr, const ndString& tag, T value);
template <class T> bool ReplaceTag(ndWString& sourceStr, const ndWString& tag, T value);

// What is between the separators, added to the array; nothing for an empty last part.
template <class ContainerType>
void SplitIntoArray(const typename ContainerType::value_type& source, const typename ContainerType::value_type& separator,
                    ContainerType& array);

}  // namespace ndStringUtils
