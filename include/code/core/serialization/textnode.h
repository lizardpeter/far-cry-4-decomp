// CTextNode: an ISerializableNode over an XML tree (partial).
#pragma once
#include "code/core/serialization/serializablenode.h"
#include "code/core/xml/ixml.h"

namespace Gear {
template <int N> class TagMarker;

struct SacListBase {
    SacListBase* m_prev;
    SacListBase* m_next;
    uint64 m_size;
};

template <class T, class Container, class Tag> class SacList : public SacListBase {
public:
    __forceinline SacList() {
        m_prev = m_next = this;
        m_size = 0;
    }
    __forceinline ~SacList() { Clear(); }
    void Clear();

private:
    uint64 m_tag;
};
}  // namespace Gear
class ndListContainerInterface;

class CTextNode : public ISerializableNode {
public:
    __forceinline CTextNode(const XmlNodeRef& node) : m_xmlNode(node), m_constXmlNode(node) { RebuildChildrenList(); }
    __forceinline CTextNode(const XmlConstNodeRef& node) : m_constXmlNode(node) { RebuildChildrenList(); }

    XmlNodeRef GetLegacyXML();
    XmlConstNodeRef GetLegacyXML() const;
    SerializableNodeRef clone() const;
    uint32 getChildCount() const;
    ISerializableNode* getChild(uint32 childIndex);
    const ISerializableNode* getChild(uint32 childIndex) const;
    ISerializableNode* findChild(const CSerializationID& tag);
    const ISerializableNode* findChild(const CSerializationID& tag) const;
    CTextNode* newChild(const CSerializationID& tag);
    void removeChild(ISerializableNode* node);
    void removeAllChildren();
    bool isTag(const CSerializationID& tag) const;
    CSerializationID getTag() const;
    uint32 getAttributesCount() const;
    void removeAttr(const CSerializationID& keyID);
    void removeAllAttributes();
    bool SaveToFile(const char* fileName) const;
    bool SaveToFile(IFile* file) const;
    bool LoadFromFile(const char* fileName);
    bool LoadFromFile(IFile* file);
    uint32 GetMemUsage() const;
    // SERIALIZABLE_NODE_DECLARE_ATTRIBUTES without getAttrVectorRawDataPtr, which stays the interface's
    SERIALIZABLE_NODE_ATTRIBUTES_1(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)
    SERIALIZABLE_NODE_ATTRIBUTES_2(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)
    SERIALIZABLE_GET(XmlNodeRef)
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint32& value);
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint32& value) const;
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint64& value);
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint64& value) const;
    SERIALIZABLE_NODE_ENCODE64(SERIALIZABLE_BOTH_ENCODE64)
    virtual void setAttrEncode64(const CSerializationID& keyID, const unsigned char* data, const uint32 size);
    virtual bool getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const;
    SERIALIZABLE_NODE_PRECISE(SERIALIZABLE_BOTH_PRECISE)
    void addChild(const CSerializationID& tag, const ISerializableNode* node);

private:
    void RebuildChildrenList();

    Gear::SacList<CTextNode, ndListContainerInterface, Gear::TagMarker<0>> m_children;
    XmlNodeRef m_xmlNode;
    XmlConstNodeRef m_constXmlNode;
};
FC4_SIZE(CTextNode, 0x40);
