#include "code/core/xml/xml.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "fc4_emit.h"

namespace std {
template <class T> void swap(T& a, T& b);  // out of line in the original
}

// 1800617D0  code/core/xml/xml.cpp:61
CXmlStringBuilder& CXmlStringBuilder::operator+=(const char* s) {
    uint32 length = (uint32)strlen(s);
    GrowIfNeeded(length);
    for (uint32 i = 0; i < length; i++)
        m_buf[m_currLen + i] = s[i];
    m_currLen += length;
    return *this;
}

// 180061890  code/core/xml/xml.cpp:70
CXmlStringBuilder& CXmlStringBuilder::operator+=(char c) {
    GrowIfNeeded(1);
    m_buf[m_currLen] = c;
    m_currLen++;
    return *this;
}

// 180061910  code/core/xml/xml.cpp:78
void CXmlStringBuilder::PushBack(char c) {
    GrowIfNeeded(1);
    m_buf[m_currLen] = c;
    m_currLen++;
}

// 180077C10  code/core/xml/xml.cpp:240
IXmlNode* CreateXmlNode(const char* tag) { return new CXmlNode(tag); }

// 180077C80  code/core/xml/xml.cpp:252
__declspec(noinline) const XmlConstNodeRef& CXmlNode::getInvalidNode() const {
    static const XmlConstNodeRef s_invalidNode(new CXmlNode("InvalidTag"));
    return FC4Opaque(s_invalidNode);
}

// 180073F30  code/core/xml/xml.cpp:265
CXmlNode::CXmlNode(const char* tag, int attributeCount, int childCount) : m_tag(tag), m_refCount(0) {
    m_attributes.Reserve(attributeCount);
    m_childs.Reserve(childCount);
}

// 18005B120  code/core/xml/xml.cpp:272
bool CXmlNode::isTag(const char* tag) const { return _stricmp(tag, m_tag.c_str()) == 0; }

// 180066940  code/core/xml/xml.cpp:277
const char* CXmlNode::getAttr(const char* key) const {
    const XmlAttribute* it = FindAttribute(key);
    return it != m_attributes.End() ? it->GetValue() : nullptr;
}

// 180064100  code/core/xml/xml.cpp:293
const char* CXmlNode::getAttr(int index) const {
    return (uint32)index < m_attributes.Size() ? m_attributes[index].GetValue() : nullptr;
}

// 180064120  code/core/xml/xml.cpp:303
const char* CXmlNode::getAttrTag(int index) const {
    return (uint32)index < m_attributes.Size() ? m_attributes[index].GetKey() : nullptr;
}

// 1800669C0  code/core/xml/xml.cpp:312
bool CXmlNode::haveAttr(const char* key) const { return FindAttribute(key) != m_attributes.End(); }

// 180066A30  code/core/xml/xml.cpp:322
void CXmlNode::removeAttr(const char* key) {
    XmlAttribute* it = const_cast<XmlAttribute*>(FindAttribute(key));
    if (it != m_attributes.End())
        m_attributes.LessItemsCopy(it, 1);
}

// 180066B00  code/core/xml/xml.cpp:331
void CXmlNode::removeAllAttributes() { m_attributes.ClearAndFree(); }

// 180066B10  code/core/xml/xml.cpp:336
void CXmlNode::ReserveAttr(int nCount) { m_attributes.Reserve(nCount); }

// 18007B010  code/core/xml/xml.cpp:341
void CXmlNode::setAttrText(const char* key, const char* value) {
    XmlAttribute* it = const_cast<XmlAttribute*>(FindAttribute(key));
    if (it != m_attributes.End()) {
        it->SetValue(value);
    } else {
        m_attributes.Resize(m_attributes.Size() + 1);
        m_attributes.End()[-1].SetKey(key);
        m_attributes.End()[-1].SetValue(value);
    }
}

// 180073FC0  code/core/xml/xml.cpp:357
XmlNodeRef CXmlNode::findChild(const char* tag) {
    for (XmlNodeRef* it = m_childs.Begin(); it != m_childs.End(); ++it) {
        if ((*it)->isTag(tag))
            return *it;
    }
    if (const char* slash = strchr(tag, '/')) {
        ndString firstTag(tag, slash - tag);
        XmlNodeRef child = findChild(firstTag.m_container.CStr());
        if (child)
            return child->findChild(slash + 1);
    }
    return nullptr;
}

// 180074220  code/core/xml/xml.cpp:381
XmlConstNodeRef CXmlNode::findChild(const char* tag) const {
    for (const XmlNodeRef* it = m_childs.Begin(); it != m_childs.End(); ++it) {
        if ((*it)->isTag(tag))
            return *it;
    }
    if (const char* slash = strchr(tag, '/')) {
        ndString firstTag(tag, slash - tag);
        XmlConstNodeRef child = findChild(firstTag.m_container.CStr());
        if (child)
            return child->findChild(slash + 1);
    }
    return nullptr;
}

// 18005B140  code/core/xml/xml.cpp:406
XmlNodeRef CXmlNode::findChildSafe(const char* tag) {
    XmlNodeRef child = findChild(tag);
    if (child)
        return child;
    return newChild(tag);
}

// 180077D20  code/core/xml/xml.cpp:416
XmlConstNodeRef CXmlNode::findChildSafe(const char* tag) const {
    XmlConstNodeRef child = findChild(tag);
    return child ? child : getInvalidNode();
}

// 18006CB10  code/core/xml/xml.cpp:428
void CXmlNode::addChild(XmlNodeRef node) { new (m_childs.Append(1)) XmlNodeRef(node); }

// 180061990  code/core/xml/xml.cpp:434
void CXmlNode::replaceChild(int index, XmlNodeRef node) { m_childs[index] = node; }

// 180077D90  code/core/xml/xml.cpp:442
XmlNodeRef CXmlNode::newChild(const char* tag) {
    XmlNodeRef node(new CXmlNode(tag));
    addChild(node);
    return node;
}

// 180066B20  code/core/xml/xml.cpp:449
void CXmlNode::removeChild(XmlNodeRef node) {
    XmlNodeRef* it = m_childs.Begin();
    while (it != m_childs.End() && it->p != node.p)
        ++it;
    if (it != m_childs.End())
        m_childs.LessItemsCopy(it, 1);
}

// 180066BB0  code/core/xml/xml.cpp:458
void CXmlNode::removeAllChildren() { m_childs.ClearAndFree(); }

// 180064140  code/core/xml/xml.cpp:463
void CXmlNode::swapChilds(int child1, int child2) { std::swap(m_childs[child1], m_childs[child2]); }

// 180066BC0  code/core/xml/xml.cpp:471
int CXmlNode::getChildCount(const char* tag) const {
    if (!tag)
        return 0;
    int count = 0;
    for (const XmlNodeRef* it = m_childs.Begin(); it != m_childs.End(); ++it) {
        if ((*it)->isTag(tag))
            count++;
    }
    return count;
}

// 1800619F0  code/core/xml/xml.cpp:490 (the two folded)
XmlNodeRef CXmlNode::getChild(int i) { return m_childs[i]; }
XmlConstNodeRef CXmlNode::getChild(int i) const { return m_childs[i]; }

// 18007B130  code/core/xml/xml.cpp:502
void CXmlNode::copyAttributes(XmlConstNodeRef fromNode) {
    int count = fromNode->getAttrCount();
    if (!count)
        return;
    XmlString::GetTableLock().Lock();
    if (m_attributes.m_properties.GetCapacity() == 0) {
        m_attributes.Resize(count);
        XmlAttribute* to = m_attributes.Begin();
        for (int i = 0; i < count; i++, ++to) {
            to->SetKey(fromNode->getAttrTag(i));
            to->SetValue(fromNode->getAttr(i));
        }
    } else {
        for (int i = 0; i < count; i++)
            setAttrText(fromNode->getAttrTag(i), fromNode->getAttr(i));
    }
    XmlString::GetTableLock().Unlock();
}

// 180077E30  code/core/xml/xml.cpp:536
XmlNodeRef CXmlNode::clone() const {
    XmlNodeRef node(new CXmlNode(getTag(), getAttrCount(), getChildCount()));
    node->copyAttributes(this);
    node->setContent(getContent());
    for (int i = 0; i < getChildCount(); i++)
        node->addChild(getChild(i)->clone());
    return node;
}

// 180061A20  code/core/xml/xml.cpp:552
void PushAndConvertToXmlString(const char* input, CXmlStringBuilder& output) {
    if (!input)
        return;
    for (; *input; input++) {
        switch ((int)*input) {
        case '"':
            output += "&quot;";
            break;
        case '&':
            output += "&amp;";
            break;
        case '\'':
            output += "&apos;";
            break;
        case '<':
            output += "&lt;";
            break;
        case '>':
            output += "&gt;";
            break;
        case 0xFF:  // never: char is signed on PC
            output += ' ';
            break;
        default:
            output.PushBack(*input);
        }
    }
}

// 180070850  code/core/xml/xml.cpp:588
void PushAndConvertToXmlString(const char* input, ndString& output) {
    if (!input)
        return;
    CXmlStringBuilder converted;
    PushAndConvertToXmlString(input, converted);
    output += converted.c_str();
}

// 180070940  code/core/xml/xml.cpp:599
void CXmlNode::getXML(ndString& xml, int level) const {
    for (int i = 0; i < level; i++)
        xml += "\t";
    xml += "<";
    xml += m_tag.c_str();
    for (const XmlAttribute* it = m_attributes.Begin(); it != m_attributes.End(); ++it) {
        xml += " ";
        xml += it->GetKey();
        xml += "=\"";
        PushAndConvertToXmlString(it->GetValue(), xml);
        xml += "\"";
    }
    if (m_content.m_container.Empty() && m_childs.Size() == 0) {
        xml += " />\r\n";
        return;
    }
    xml += ">";
    PushAndConvertToXmlString(m_content.m_container.CStr(), xml);
    if (m_childs.Size()) {
        xml += "\r\n";
        for (const XmlNodeRef* it = m_childs.Begin(); it != m_childs.End(); ++it)
            (*it)->getXML(xml, level + 1);
        for (int i = 0; i < level; i++)
            xml += "\t";
    }
    xml += "</";
    xml += m_tag.c_str();
    xml += ">\r\n";
}

// 180066C40  code/core/xml/xml.cpp:675
bool CXmlNode::getXML(IFile* file, int level) const {
    CXmlStringBuilder xml;
    xml.PushBack('\t', level);
    xml.PushBack('<');
    xml += m_tag.c_str();
    for (const XmlAttribute* it = m_attributes.Begin(); it != m_attributes.End(); ++it) {
        xml.PushBack(' ');
        xml += it->GetKey();
        xml += "=\"";
        PushAndConvertToXmlString(it->GetValue(), xml);
        xml.PushBack('"');
    }
    if (m_content.m_container.Empty() && m_childs.Size() == 0) {
        xml += " />\r\n";
        return file->Write(xml.c_str(), xml.Size()) == xml.Size();
    }
    bool result = true;
    xml.PushBack('>');
    PushAndConvertToXmlString(m_content.m_container.CStr(), xml);
    if (m_childs.Size()) {
        xml += "\r\n";
        result = file->Write(xml.c_str(), xml.Size()) == xml.Size();
        xml.Clear();
        for (const XmlNodeRef* it = m_childs.Begin(); it != m_childs.End(); ++it)
            result &= (*it)->getXML(file, level + 1);
        xml.PushBack('\t', level);
    }
    xml += "</";
    xml += m_tag.c_str();
    xml += ">\r\n";
    result &= file->Write(xml.c_str(), xml.Size()) == xml.Size();
    return result;
}

// 18005B1B0  code/core/xml/xml.cpp:753
bool CXmlNode::saveToFile(const char* fileName) const {
    IFile* file = CFileManager::GetInstance()->FileOpen(fileName, IFileSystem::OpenAccess_SequentialWrite, false);
    if (!file)
        return false;
    bool result = getXML(file, 0);
    CFileManager::GetInstance()->FileClose(file);
    return result;
}

// 18005B220  code/core/xml/xml.cpp:771
bool CXmlNode::saveToFile(IFile* file) const { return getXML(file, 0); }
