#include "code/core/xml/readonlyxml.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "code/core/containers/vector.h"
#include "code/core/serialization/binarynodeutil.h"
#include "code/core/xml/xml.h"
#include "fc4_emit.h"

// The document being built (partial).
struct CReadOnlyXmlContext {
    char m_stringSet[0x30];  // an ndSet<CReadOnlyString>: the strings that are in the dictionary already
    ndVector<unsigned char> m_dictionary;
    uint32 m_numNodes;
    uint32 m_numAttrs;
};
FC4_EXTERN_STATIC(CReadOnlyXmlContext, gs_context);

// 180063FD0  code/core/xml/readonlyxml.cpp:17
__declspec(noinline) const XmlConstNodeRef& CReadOnlyXmlNode::getInvalidNode() const {
    static const XmlConstNodeRef s_invalidNode(new CReadOnlyXmlNode);
    return FC4Opaque(s_invalidNode);
}

// 18005AD50  code/core/xml/readonlyxml.cpp:45
void CReadOnlyXmlNode::DestroyReadOnlyXmlNode(CReadOnlyXmlNode* node) {
    for (uint32 i = 0; i < node->m_childCount; i++)
        DestroyReadOnlyXmlNode(&node->m_childs[i]);
    CMemMng::NFree(node->m_attributes);
    delete[] node->m_childs;
}

// 18006C7B0  code/core/xml/readonlyxml.cpp:108
CReadOnlyXmlNode* CReadOnlyXmlNode::LoadNodesFromBuffer(const signed char* buffer, uint32) {
    buffer++;  // 0: what tells it from XML text
    unsigned char version = *buffer++;
    uint32 dictSize, numNodes, numAttrs;
    ReadPackedSize(buffer, dictSize);
    ReadPackedSize(buffer, numNodes);
    ReadPackedSize(buffer, numAttrs);
    if (numNodes == 0)
        return nullptr;
    signed char* memory = (signed char*)CMemMng::NMalloc(
        dictSize + (uint32)sizeof(CReadOnlyXml) + (uint32)sizeof(CReadOnlyXmlNode) * numNodes +
            (uint32)sizeof(CReadOnlyAttribute) * numAttrs, 0);
    CReadOnlyXml* xml = new (memory) CReadOnlyXml;
    memory += sizeof(CReadOnlyXml);
    CReadOnlyXmlNode* root = new (memory) CReadOnlyXmlNode;
    memory += sizeof(CReadOnlyXmlNode);
    root->LoadFromBuffer(buffer, memory, xml);
    xml->m_dict = (char*)memory;
    memcpy(xml->m_dict, buffer, dictSize);
    xml->m_numAttrs = numAttrs;
    xml->m_dictSize = dictSize;
    xml->m_numNodes = numNodes;
    xml->m_version = version;
    return root;
}

// 18005ADD0  code/core/xml/readonlyxml.cpp:183  Each node counts the document's dictionary.
uint32 CReadOnlyXmlNode::SizeOf() const {
    uint32 size = (uint32)(sizeof(*this) + m_attrCount * sizeof(CReadOnlyAttribute));
    if (m_childCount) {
        for (uint32 i = 0; i < m_childCount; i++)
            size += static_cast<const IXmlNode*>(&m_childs[i])->SizeOf();
    }
    if (m_xml)
        size += (uint32)sizeof(CReadOnlyXml) + m_xml->m_dictSize;
    return size;
}

// 18006C910  code/core/xml/readonlyxml.cpp:248
void CReadOnlyXmlNode::setTag(const char* tag) { m_tag = AddReadOnlyString(tag); }

// 18006C930  code/core/xml/readonlyxml.cpp:253
void CReadOnlyXmlNode::setContent(const char* content) { m_content = AddReadOnlyString(content); }

// 18006C950  code/core/xml/readonlyxml.cpp:258
void CReadOnlyXmlNode::transferContent(ndStringBase<char>& content) {
    m_content = AddReadOnlyString(content.m_container.CStr());
}

// 18006C990  code/core/xml/readonlyxml.cpp:263
void CReadOnlyXmlNode::setAttrInternal(const char* key, const char* value) {
    long keyOffset = AddReadOnlyString(key);
    long valueOffset = AddReadOnlyString(value);
    uint32 free = 0;
    for (uint32 i = 0; i < m_attrCount; i++) {
        if (m_attributes[i].m_key == -1) {
            free = i;
            break;
        }
        if (m_attributes[i].m_key == keyOffset) {
            m_attributes[i].m_offsetValue = valueOffset;
            return;
        }
    }
    m_attributes[free].m_key = keyOffset;
    m_attributes[free].m_offsetValue = valueOffset;
}

// 18005AED0  code/core/xml/readonlyxml.cpp:287  Names don't depend on case.
long CReadOnlyXmlNode::findAttr(const char* key) const {
    for (uint32 i = 0; i < m_attrCount; i++) {
        if (_stricmp(key, m_xml->m_dict + m_attributes[i].m_key) == 0)
            return i;
    }
    return -1;
}

// 18005AF50  code/core/xml/readonlyxml.cpp:313
void CReadOnlyXmlNode::AddRef() const {
    if (m_xml)
        m_xml->m_refCount++;
}

// 18005AF60  code/core/xml/readonlyxml.cpp:321
void CReadOnlyXmlNode::Release() const {
    if (m_xml) {
        if (--m_xml->m_refCount <= 0)
            CMemMng::NFree(m_xml);
    }
}

// 1800667C0  code/core/xml/readonlyxml.cpp:329
void CReadOnlyXmlNode::saveNodeToFile(IFile* file) const {
    CBinaryNodeUtils::WritePackedSize(file, m_tag);
    CBinaryNodeUtils::WritePackedSize(file, m_content);
    CBinaryNodeUtils::WritePackedSize(file, m_attrCount);
    CBinaryNodeUtils::WritePackedSize(file, m_childCount);
    for (uint32 i = 0; i < m_attrCount; i++) {
        CBinaryNodeUtils::WritePackedSize(file, m_attributes[i].m_type);
        CBinaryNodeUtils::WritePackedSize(file, m_attributes[i].m_key);
        CBinaryNodeUtils::WritePackedSize(file, m_attributes[i].m_offsetValue);
    }
    for (uint32 i = 0; i < m_childCount; i++)
        m_childs[i].saveNodeToFile(file);
}

// 1800696D0  code/core/xml/readonlyxml.cpp:349
bool CReadOnlyXmlNode::saveToFile(IFile* file) const {
    SaveToFile(file, this);
    return true;
}

// 1800696F0  code/core/xml/readonlyxml.cpp:355  Opened without EOpenAccess_Write, as in the original.
bool CReadOnlyXmlNode::saveToFile(const char* fileName) const {
    if (m_xml) {
        if (IFile* file =
                CFileManager::GetInstance()->FileOpen(fileName, IFileSystem::OpenAccess_SequentialWrite, false)) {
            SaveToFile(file, this);
            CFileManager::GetInstance()->FileClose(file);
            return true;
        }
    }
    return false;
}

// 180069760  code/core/xml/readonlyxml.cpp:375
void CReadOnlyXmlNode::LoadFromBuffer(const signed char*& buffer, signed char*& memory, CReadOnlyXml* xml) {
    m_xml = xml;
    ReadPackedSize(buffer, m_tag);
    ReadPackedSize(buffer, m_content);
    ReadPackedSize(buffer, m_attrCount);
    ReadPackedSize(buffer, m_childCount);
    if (m_attrCount == 0) {
        m_attributes = nullptr;
    } else {
        m_attributes = (CReadOnlyAttribute*)memory;
        memory += m_attrCount * (uint64)sizeof(CReadOnlyAttribute);
        for (uint32 i = 0; i < m_attrCount; i++) {
            uint32 value;
            ReadPackedSize(buffer, value);
            m_attributes[i].m_type = value;
            ReadPackedSize(buffer, value);
            m_attributes[i].m_key = value;
            ReadPackedSize(buffer, m_attributes[i].m_offsetValue);
        }
    }
    if (m_childCount == 0) {
        m_childs = nullptr;
    } else {
        m_childs = (CReadOnlyXmlNode*)memory;
        memory += m_childCount * (uint64)sizeof(CReadOnlyXmlNode);
        for (uint32 i = 0; i < m_childCount; i++) {
            new (&m_childs[i]) CReadOnlyXmlNode;
            m_childs[i].LoadFromBuffer(buffer, memory, xml);
        }
    }
}

// 18005AF90  code/core/xml/readonlyxml.cpp:420
const char* CReadOnlyXmlNode::getAttr(int index) const {
    if (index == -1)
        return nullptr;
    return m_xml->m_dict + m_attributes[index].m_offsetValue;
}

// 18005AFB0  code/core/xml/readonlyxml.cpp:429
const char* CReadOnlyXmlNode::getAttr(const char* key) const {
    long index = findAttr(key);
    if (index == -1)
        return nullptr;
    return m_xml->m_dict + m_attributes[index].m_offsetValue;
}

// 18005AFF0  code/core/xml/readonlyxml.cpp:439
const char* CReadOnlyXmlNode::getAttrTag(int index) const {
    if ((uint32)index < m_attrCount)
        return m_xml->m_dict + m_attributes[index].m_key;
    return nullptr;
}

// 18005B010  code/core/xml/readonlyxml.cpp:448
bool CReadOnlyXmlNode::haveAttr(const char* key) const { return findAttr(key) != -1; }

// 18005B030  code/core/xml/readonlyxml.cpp:458
int CReadOnlyXmlNode::getChildCount(const char* tag) const {
    if (m_tag == ~0u)
        return 0;
    int count = 0;
    for (uint32 i = 0; i < m_childCount; i++) {
        if (static_cast<const IXmlNode*>(&m_childs[i])->isTag(tag))
            count++;
    }
    return count;
}

// 1801C2630, 18055C6C0  code/core/xml/readonlyxml.cpp (folded)
int CReadOnlyXmlNode::getChildCount() const { return m_childCount; }
int CReadOnlyXmlNode::getAttrCount() const { return m_attrCount; }

// 18005B0E0, 18005B0C0, 1814F19E0  code/core/xml/readonlyxml.cpp:672 to 714  A read-only node ignores these.
void CReadOnlyXmlNode::copyAttributes(XmlConstNodeRef) {}
void CReadOnlyXmlNode::addChild(XmlNodeRef) {}
void CReadOnlyXmlNode::replaceChild(int, XmlNodeRef) {}
void CReadOnlyXmlNode::removeChild(XmlNodeRef) {}
void CReadOnlyXmlNode::removeAllChildren() {}
void CReadOnlyXmlNode::swapChilds(int, int) {}
void CReadOnlyXmlNode::ReserveAttr(int) {}
void CReadOnlyXmlNode::removeAttr(const char*) {}
void CReadOnlyXmlNode::removeAllAttributes() {}

// 1800695E0  code/core/xml/readonlyxml.cpp:150  Without a document, the one being built. The version is written as 0.
void CReadOnlyXmlNode::SaveToFile(IFile* file, const CReadOnlyXmlNode* node) {
    unsigned char byte = 0;
    file->Write(&byte, sizeof(byte));
    byte = 0;
    file->Write(&byte, sizeof(byte));
    CBinaryNodeUtils::WritePackedSize(file, node->m_xml ? node->m_xml->m_dictSize : gs_context.m_dictionary.Size());
    CBinaryNodeUtils::WritePackedSize(file, node->m_xml ? node->m_xml->m_numNodes : gs_context.m_numNodes);
    CBinaryNodeUtils::WritePackedSize(file, node->m_xml ? node->m_xml->m_numAttrs : gs_context.m_numAttrs);
    node->saveNodeToFile(file);
    if (node->m_xml)
        file->Write(node->m_xml->m_dict, node->m_xml->m_dictSize);
    else
        file->Write(gs_context.m_dictionary.Begin(), gs_context.m_dictionary.Size());
}

// 180064040  code/core/xml/readonlyxml.cpp:299  a node of no document, and of no parent
XmlNodeRef CReadOnlyXmlNode::newChild(const char*) { return new CReadOnlyXmlNode; }

// 180072B70  code/core/xml/readonlyxml.cpp:473
XmlNodeRef CReadOnlyXmlNode::findChild(const char* tag) {
    for (uint32 i = 0; i < m_childCount; i++) {
        if (m_childs[i].isTag(tag))
            return &m_childs[i];
    }
    if (const char* slash = strchr(tag, '/')) {
        ndString firstTag(tag, slash - tag);
        XmlNodeRef child = findChild(firstTag.m_container.CStr());
        if (child)
            return child->findChild(slash + 1);
    }
    return nullptr;
}

// 180072DC0  code/core/xml/readonlyxml.cpp:499
XmlConstNodeRef CReadOnlyXmlNode::findChild(const char* tag) const {
    for (uint32 i = 0; i < m_childCount; i++) {
        if (m_childs[i].isTag(tag))
            return &m_childs[i];
    }
    if (const char* slash = strchr(tag, '/')) {
        ndString firstTag(tag, slash - tag);
        XmlConstNodeRef child = findChild(firstTag.m_container.CStr());
        if (child)
            return child->findChild(slash + 1);
    }
    return nullptr;
}

// 180064090  code/core/xml/readonlyxml.cpp:525
XmlConstNodeRef CReadOnlyXmlNode::findChildSafe(const char* tag) const {
    XmlConstNodeRef child = findChild(tag);
    return child ? child : getInvalidNode();
}

// 180079160  code/core/xml/readonlyxml.cpp:535  as a tree that can be changed
XmlNodeRef CReadOnlyXmlNode::clone() const {
    XmlNodeRef node(new CXmlNode(getTag(), getAttrCount(), getChildCount()));
    for (uint32 i = 0; i < m_attrCount; i++) {
        char* value = m_xml->m_dict + m_attributes[i].m_offsetValue;
        node->setAttr(m_xml->m_dict + m_attributes[i].m_key, value);
    }
    node->setContent(getContent());
    for (int i = 0; i < getChildCount(); i++)
        node->addChild(getChild(i)->clone());
    return node;
}

// 18006F060  code/core/xml/readonlyxml.cpp:664  as a binary document, not as text
void CReadOnlyXmlNode::getXML(ndString& xml, int) const {
    CMemoryStreamFile file;
    SaveToFile(&file, this);
    if (const char* data = file.GetData())
        xml.Append(data, (uint32)file.GetSize());
}
