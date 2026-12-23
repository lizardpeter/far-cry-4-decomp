#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"

class CExtensionConfig {
public:
    struct SConfigInfo {
        uint32 m_classID;  // a CStringID
        ndStringBase<char> m_className;
        ndVector<ndStringBase<char>> m_sourceExt;
        ndStringBase<char> m_targetExt;  // with its dot
        ndVector<ndStringBase<char>> m_compileDependencies;
    };

    const SConfigInfo* GetInfoFromSource(const char* path);

protected:
    FC4_EXTERN_MEMBER CExtensionConfig* ms_instance;
    friend class CPathID;
};
FC4_OFFSET(CExtensionConfig::SConfigInfo, m_targetExt, 0x20);
