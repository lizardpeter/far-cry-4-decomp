#include "code/engineservices/nomadobject/uitype.h"
#include "code/core/serialization/textnode.h"

// 1800CEAB0  code/engineservices/nomadobject/uitype.cpp:7
void UiBasicType::SaveDescription(const XmlNodeRef& xmlNode) {
    if (m_UiFlags & eHidden)
        CTextNode(xmlNode).setAttr(CSerializationID(0x8FF1EC8B, "Hidden"), true);
    if (m_UiFlags & eDisable)
        CTextNode(xmlNode).setAttr(CSerializationID(0x80F874CD, "Disable"), true);
    if (m_description)
        CTextNode(xmlNode).setAttr(CSerializationID(0xEB78CFF1, "Description"), m_description);
    if (m_minMax)
        m_minMax->SaveToXml(xmlNode);
}
