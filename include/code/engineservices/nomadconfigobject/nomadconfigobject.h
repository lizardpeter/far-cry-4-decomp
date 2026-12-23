// CNomadConfigObject: settings read from an XML file. Its members carry a UiNomadConfigObject, which says where each is
// kept.
#pragma once
#include "code/engineservices/nomadobject/member.h"
#include "code/engineservices/nomadobject/nomadobject.h"
#include "code/engineservices/nomadobject/uitype.h"

struct UiNomadConfigObject : UiGenericType {
    enum EFlags {  // our names, from the attributes they write
        eUseInConsole = 1,
        eUseInProfile = 2,
        eUseInConfig = 4,
        eConsoleInt = 8,
        eConsoleFloat = 0x10,
        eOverwriteSource = 0x20,
    };

    __forceinline UiNomadConfigObject(uint32 flags, const char* consoleHelp = "", const char* consolePrefix = "",
                                      uint32 consoleGroup = 1, bool consoleDeveloperOnly = true)
        : m_flags(flags), m_consoleHelp(consoleHelp), m_consolePrefix(consolePrefix), m_consoleGroup(consoleGroup),
          m_consoleDeveloperOnly(consoleDeveloperOnly) {}

    DUNIA_NEW

    FC4_EMIT void SaveDescription(const XmlNodeRef& xmlNode) override {  // line 48
        if (m_flags & eUseInConsole) {
            xmlNode->setAttr("UseInConsole", 1);
            xmlNode->setAttr("ConsoleHelp", m_consoleHelp);
            xmlNode->setAttr("ConsolePrefix", m_consolePrefix);
            xmlNode->setAttr("ConsoleGroup", m_consoleGroup);
            xmlNode->setAttr("ConsoleDeveloperOnly", m_consoleDeveloperOnly);
            if (m_flags & eConsoleInt)
                xmlNode->setAttr("ConsoleInt", 1);
            else if (m_flags & eConsoleFloat)
                xmlNode->setAttr("ConsoleFloat", 1);
            if (m_flags & eOverwriteSource)
                xmlNode->setAttr("OverwriteSource", 1);
        }
        if (m_flags & eUseInProfile)
            xmlNode->setAttr("UseInProfile", 1);
        if (m_flags & eUseInConfig)
            xmlNode->setAttr("UseInConfig", 1);
    }

    uint32 m_flags;
    const char* m_consoleHelp;
    const char* m_consolePrefix;
    uint32 m_consoleGroup;
    bool m_consoleDeveloperOnly;
};
FC4_SIZE(UiNomadConfigObject, 0x28);

class CNomadConfigObject : public CNomadObject {
    DECLARE_NOMAD_OBJECT(CNomadConfigObject, CNomadObject)  // line 91

    CNomadConfigObject();

    // Hides CNomadObject::Save: only the members of the current kind (profile or config) are saved.
    void Save(ISerializableNode* node) const;
    void SaveConfig(ISerializableNode* node, const char* serializationTag) const;
    bool LoadDefault();
    void Initialize();

    FC4_EMIT virtual const char* GetDefaultFilePath() const { return nullptr; }
    FC4_EMIT virtual const char* GetOverrideFilePath() const { return nullptr; }

protected:
    FC4_EXTERN_MEMBER const char* s_useInProfileTag;  // "UseInProfile"
    FC4_EXTERN_MEMBER const char* s_useInConfigTag;   // "UseInConfig"
    FC4_EXTERN_MEMBER const char* s_currentTag;       // one of them; the profile's to begin with
};
FC4_SIZE(CNomadConfigObject, 8);
