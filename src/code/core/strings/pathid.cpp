#include "code/core/strings/pathid.h"
#include "code/core/basic/crc.h"
#include "code/core/strings/extensionconfig.h"

class CFileManager {
public:
    void FormatPath(const char* path, char* out, int size) const;

protected:
    FC4_EXTERN_MEMBER CFileManager* ms_instance;
    friend class CPathID;
};
namespace ndStringUtils {
const char* FindFullExtension(const char* path);
}

// 1818541A0  code/core/strings/pathid.cpp:46
CPathID::CPathID() : m_value(~0ull) {}

// 18006AD40  code/core/strings/pathid.cpp:51
CPathID::CPathID(const char* path) { SetContentPrivate(path, eAutoFormat); }

// 18143B2A0  code/core/strings/pathid.cpp:61
CPathID::CPathID(uint64 id) : m_value(id) {}

// 180068530  code/core/strings/pathid.cpp:66
CPathID::CPathID(const char* path, EFormat format) { SetContentPrivate(path, format); }

// 1800725B0  code/core/strings/pathid.cpp:130
ndStringBase<char> CPathID::LogStr() const {
    char buffer[32];
    _ui64toa(m_value, buffer, 10);
    return ndStringBase<char>(buffer);
}

// 180068550  code/core/strings/pathid.cpp:150
void CPathID::SetContent(const char* path) { SetContentPrivate(path, eAutoFormat); }

// 180062530  code/core/strings/pathid.cpp:160
void CPathID::SetContentPrivate(const char* path, EFormat format) {
    char buffer[0x104];
    buffer[0] = 0;
    if (path && !(format & eNoPathFormat)) {
        CFileManager::ms_instance->FormatPath(path, buffer, sizeof(buffer));
        path = buffer;
    }
    if (!(format & eNoExtensionFormat) && CExtensionConfig::ms_instance) {
        if (const CExtensionConfig::SConfigInfo* info = CExtensionConfig::ms_instance->GetInfoFromSource(path)) {
            // The source extension is replaced in place, the caller's buffer included when the path wasn't formatted.
            char* extension = const_cast<char*>(ndStringUtils::FindFullExtension(path));
            const char* target = info->m_targetExt.m_container.CStr() + 1;
            while ((*extension++ = *target++)) {
            }
        }
    }
    m_value = path && *path ? CreateCRC64NoCase(path) : ~0ull;
}
