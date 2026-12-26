#include "code/engineservices/nomadobject/enummember.h"

// 1800C0600  code/engineservices/nomadobject/enummember.cpp:6
CEnumMember::CEnumMember(const char* enumName) : CMemberBase(enumName, 0), m_remoteContainerPtr(nullptr) {}

// 1800D8730  code/engineservices/nomadobject/enummember.cpp:11
void CEnumMember::GetUiInfo(const CNomadObject*, const XmlNodeRef& xmlNode) {
    XmlNodeRef enumNode = xmlNode->newChild(m_propertyID.GetString());
    if (m_remoteContainerPtr) {
        for (const auto *i = m_remoteContainerPtr->Begin(), *end = m_remoteContainerPtr->End(); i != end; ++i) {
            XmlNodeRef valueNode = enumNode->newChild("enum");
            valueNode->setAttr("Value", i->first);
            valueNode->setAttr("CustomValue", i->second);
        }
    } else {
        for (const SEnumValue *i = m_localContainer.Begin(), *end = m_localContainer.End(); i != end; ++i) {
            XmlNodeRef valueNode = enumNode->newChild("enum");
            valueNode->setAttr("Value", i->m_valueName);
            if (i->m_hasCustomValue)
                valueNode->setAttr("CustomValue", i->m_customValue);
        }
    }
}
