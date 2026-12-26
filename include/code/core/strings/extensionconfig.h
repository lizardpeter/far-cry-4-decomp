// CExtensionConfig: which extension a source file's becomes when it is compiled (engine/ResourceConfig.xml).
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"

class XmlNodeRef;

class CExtensionConfig {
public:
    DUNIA_NEW

    struct SConfigInfo {
        void LoadFromXML(XmlNodeRef& xml);

        uint32 m_classID;  // a CStringID
        ndStringBase<char> m_className;
        ndVector<ndStringBase<char>> m_sourceExt;  // with their dots
        ndStringBase<char> m_targetExt;            // with its dot
        ndVector<ndStringBase<char>> m_compileDependencies;
    };

    const SConfigInfo* GetInfoFromSource(const char* source);  // null when the extension isn't configured

protected:
    CExtensionConfig();
    virtual ~CExtensionConfig() {}
    void LoadFromXML(XmlNodeRef& xml);
    void LoadFromXML(const char* filepath);

    ndVector<SConfigInfo> m_resInfos;

    FC4_EXTERN_MEMBER CExtensionConfig* ms_instance;
    friend class CPathID;
};
FC4_OFFSET(CExtensionConfig::SConfigInfo, m_targetExt, 0x20);
FC4_SIZE(CExtensionConfig::SConfigInfo, 0x38);
FC4_SIZE(CExtensionConfig, 0x18);
