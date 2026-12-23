#include "code/core/strings/stringid.h"
#include "code/core/basic/crc.h"
#include "code/core/containers/fixedstring.h"
#include "code/core/containers/stringutils.h"

// 18005F830  code/core/strings/stringid.cpp:182
void CStringID::SetContent(const char* content, bool noCase, bool resolve) {
    SetContent(content, noCase, resolve, content ? (uint32)strlen(content) : 0);
}

// 18004C3E0  code/core/strings/stringid.cpp:188
void CStringID::SetContent(const char* content, bool noCase, bool, uint32 length) {
    if (!content || length == 0) {
        m_value = InvalidID;
        return;
    }
    m_value = noCase ? CreateCRCNoCase(content, length) : CreateCRC(content, length);
}

// 180065790  code/core/strings/stringid.h:360
ndFixedString<511> CStringID::LogStr() const {
    char buffer[32] = "0x";
    ndStringUtils::FormatAsHex32Upper(buffer + 2, m_value);
    return ndFixedString<511>(buffer);
}
