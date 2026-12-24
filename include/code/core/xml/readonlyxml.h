// CReadOnlyXmlNode: a binary XML document in one block: CReadOnlyXml, the nodes with their attributes and children
// arrays, then the dictionary their strings are offsets into. docs/serialization.md describes the file format.
#pragma once
#include "code/core/xml/ixml.h"

class CReadOnlyXml {
public:
    __forceinline CReadOnlyXml() : m_dict(nullptr), m_refCount(0) {}

    char* m_dict;  // null-terminated strings
    unsigned char m_version;
    uint32 m_dictSize;
    uint32 m_numNodes;
    uint32 m_numAttrs;
    int m_refCount;  // of all the references to its nodes
};
FC4_SIZE(CReadOnlyXml, 0x20);

class CReadOnlyAttribute {
public:
    int m_type : 8;  // always 0
    int m_key : 24;  // an offset in the dictionary
    union {
        uint32 m_offsetValue;
        int m_intValue;
        float m_floatValue;
    };
};
FC4_SIZE(CReadOnlyAttribute, 8);

class CReadOnlyXmlNode : public IXmlNode {
public:
    __forceinline CReadOnlyXmlNode()
        : m_childCount(0), m_childs(nullptr), m_attrCount(0), m_attributes(nullptr), m_content(~0u), m_tag(~0u),
          m_xml(nullptr) {}
    DUNIA_NEW

    virtual uint32 SizeOf() const;
    virtual void AddRef() const;
    virtual void Release() const;
    virtual const char* getTag() const { return m_xml->m_dict + m_tag; }  // line 113
    virtual void setTag(const char* tag);
    virtual bool isTag(const char* tag) const { return _stricmp(tag, m_xml->m_dict + m_tag) == 0; }  // line 117
    virtual const char* getContent() const { return m_xml->m_dict + m_content; }                     // line 120
    virtual void setContent(const char* content);
    virtual void transferContent(ndStringBase<char>& content);
    virtual bool saveToFile(const char* fileName) const;
    virtual bool saveToFile(IFile* file) const;

    // Adds a string to the document being built; returns its offset.
    static long AddReadOnlyString(const char* string);
    // Null for a document without nodes. The size isn't checked.
    static CReadOnlyXmlNode* LoadNodesFromBuffer(const signed char* buffer, uint32 size);
    static void SaveToFile(IFile* file, const CReadOnlyXmlNode* node);
    static XmlNodeRef CreateReadOnlyXmlNode(XmlConstNodeRef node);  // a copy
    static void DestroyReadOnlyXmlNode(CReadOnlyXmlNode* node);  // what InitNode made below it
    // `memory` moves past what the node's arrays take.
    void LoadFromBuffer(const signed char*& buffer, signed char*& memory, CReadOnlyXml* xml);
    void saveNodeToFile(IFile* file) const;

private:
    const XmlConstNodeRef& getInvalidNode() const;
    void setAttrInternal(const char* key, const char* value);
    long findAttr(const char* key) const;  // -1 when there is none
    static __forceinline void ReadPackedSize(const signed char*& buffer, uint32& size) {
        unsigned char byteSize = *buffer++;
        if (byteSize < 0xFE) {
            size = byteSize;
        } else {
            size = *(const uint32*)buffer;
            buffer += sizeof(uint32);
        }
    }

    virtual void copyAttributes(XmlConstNodeRef fromNode);
    virtual const char* getAttr(const char* key) const;
    virtual const char* getAttr(int index) const;
    virtual int getAttrCount() const;
    virtual const char* getAttrTag(int index) const;
    virtual bool haveAttr(const char* key) const;
    virtual void addChild(XmlNodeRef node);
    virtual void replaceChild(int index, XmlNodeRef node);
    virtual XmlNodeRef newChild(const char* tag);
    virtual void removeChild(XmlNodeRef node);
    virtual void removeAllChildren();
    virtual void swapChilds(int a, int b);
    virtual int getChildCount() const;
    virtual int getChildCount(const char* tag) const;
    virtual XmlNodeRef getChild(int index) { return XmlNodeRef(m_childs + index); }  // line 186
    virtual XmlConstNodeRef getChild(int index) const { return XmlConstNodeRef(m_childs + index); }
    virtual XmlNodeRef findChild(const char* tag);
    virtual XmlConstNodeRef findChild(const char* tag) const;
    virtual XmlNodeRef findChildSafe(const char* tag);
    virtual XmlConstNodeRef findChildSafe(const char* tag) const;
    virtual XmlNodeRef clone() const;
    virtual void getXML(ndStringBase<char>& xml, int level) const;
    virtual bool getXML(IFile* file, int level) const;
    virtual void ReserveAttr(int count);
    virtual void setAttrText(const char*, const char*) {}  // line 215
    virtual void removeAttr(const char* key);
    virtual void removeAllAttributes();

    uint32 m_childCount;
    CReadOnlyXmlNode* m_childs;
    uint32 m_attrCount;
    CReadOnlyAttribute* m_attributes;
    uint32 m_content;  // offsets in the dictionary
    uint32 m_tag;
    CReadOnlyXml* m_xml;
};
FC4_SIZE(CReadOnlyXmlNode, 0x38);
