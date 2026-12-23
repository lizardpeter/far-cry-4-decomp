#include "code/engineservices/nomadconfigobject/nomadconfigobject.h"

FC4_CRT int sscanf(const char* s, const char* format, ...);

// 1800CE010, 1800C9400  code/engineservices/nomadconfigobject/nomadconfigobject.cpp:10
BEGIN_NOMAD_PROPERTIES(CNomadConfigObject)
END_NOMAD_PROPERTIES

// 1800BB920  code/engineservices/nomadconfigobject/nomadconfigobject.cpp:19
CNomadConfigObject::CNomadConfigObject() {}

// 1800D8690  code/engineservices/nomadconfigobject/nomadconfigobject.cpp:24
void CNomadConfigObject::Initialize() { LoadDefault(); }

// 1800C04E0  code/engineservices/nomadconfigobject/nomadconfigobject.cpp:34
void CNomadConfigObject::SaveConfig(ISerializableNode* node, const char* serializationTag) const {
    const ndVector<CMemberBase*>& members = GetDescriptor().ms_members;
    for (CMemberBase *const *i = members.Begin(), *const *end = members.End(); i != end; ++i) {
        // Whether a member is wanted is only known from its description.
        XmlNodeRef description = CreateXmlNode("MemberDescription");
        (*i)->GetUiInfo(this, description);
        if (description->getChildCount()) {
            int serialize = 0;
            if (const char* text = description->getChild(0)->getAttr(serializationTag))
                sscanf(text, "%i", &serialize);
            if (serialize)
                (*i)->Save(this, node);
        }
    }
}

// 1800C05F0  code/engineservices/nomadconfigobject/nomadconfigobject.cpp:61
void CNomadConfigObject::Save(ISerializableNode* node) const { SaveConfig(node, s_currentTag); }
