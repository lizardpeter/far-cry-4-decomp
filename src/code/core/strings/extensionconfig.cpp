#include "code/core/strings/extensionconfig.h"
#include "code/core/containers/stringutils.h"

// 18007BE00  code/core/strings/extensionconfig.cpp:9
CExtensionConfig::CExtensionConfig() { LoadFromXML("engine/ResourceConfig.xml"); }

// 180062460  code/core/strings/extensionconfig.cpp:40  Case matters: CPathID looks names up in lower case.
const CExtensionConfig::SConfigInfo* CExtensionConfig::GetInfoFromSource(const char* source) {
    const char* extension = ndStringUtils::FindFullExtension(source);
    if (!extension || !*extension)
        return nullptr;
    extension--;  // back to the dot
    uint32 count = m_resInfos.Size();
    for (uint32 i = 0; i < count; i++) {
        const SConfigInfo& info = m_resInfos[i];
        uint32 extensionCount = info.m_sourceExt.Size();
        for (uint32 j = 0; j < extensionCount; j++) {
            if (strcmp(info.m_sourceExt[j].m_container.CStr(), extension) == 0)
                return &info;
        }
    }
    return nullptr;
}
