// CXmlNode: the XML tree that can be changed. Its tags and attributes are strings shared by all trees.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/thread/critsection.h"
#include "code/core/xml/ixml.h"

// A string in the global table, counted there. No string and the empty one aren't in it.
class XmlString {
public:
    __forceinline XmlString() : m_str(nullptr) {}
    __forceinline XmlString(const char* str) { Insert(str); }
    __forceinline ~XmlString() { Remove(); }
    __forceinline void operator=(const char* str) {
        if (m_str != str) {
            Remove();
            Insert(str);
        }
    }
    __forceinline const char* c_str() const { return m_str; }

    static __forceinline CCritSection& GetTableLock() { return s_tableLock; }

private:
    XmlString(const XmlString& other);
    void Insert(const char* str);
    void Remove();

    const char* m_str;

    FC4_EXTERN_MEMBER CCritSection s_tableLock;
};
FC4_SIZE(XmlString, 8);

class XmlAttribute {
public:
    __forceinline bool IsKey(const char* key) const { return _stricmp(m_key.c_str(), key) == 0; }  // our name
    __forceinline void SetKey(const char* key) { m_key = key; }
    __forceinline void SetValue(const char* value) { m_value = value; }
    __forceinline const char* GetKey() const { return m_key.c_str(); }
    __forceinline const char* GetValue() const { return m_value.c_str(); }

private:
    XmlString m_key;
    XmlString m_value;
};
FC4_SIZE(XmlAttribute, 0x10);

// The original has this inline, around ResizeInternal.
template <> __forceinline void ndVector<XmlAttribute>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, XmlAttribute());
}

class CXmlNode : public IXmlNode {
public:
    __forceinline CXmlNode(const char* tag) : m_tag(tag), m_refCount(0) {}
    CXmlNode(const char* tag, int attributeCount, int childCount);
    __forceinline ~CXmlNode() {}
    DUNIA_NEW

    uint32 SizeOf() const override { return sizeof(*this); }
    void AddRef() const override { m_refCount++; }  // line 27
    void Release() const override {                 // line 29
        if (--m_refCount <= 0)
            delete const_cast<CXmlNode*>(this);
    }
    const char* getTag() const override { return m_tag.c_str(); }
    void setTag(const char* tag) override { m_tag = tag; }  // line 35
    bool isTag(const char* tag) const override;
    void copyAttributes(XmlConstNodeRef fromNode) override;
    const char* getAttr(const char* key) const override;
    const char* getAttr(int index) const override;
    int getAttrCount() const override { return m_attributes.Size(); }
    const char* getAttrTag(int index) const override;
    bool haveAttr(const char* key) const override;
    void addChild(XmlNodeRef node) override;
    void replaceChild(int index, XmlNodeRef node) override;
    XmlNodeRef newChild(const char* tag) override;
    void removeChild(XmlNodeRef node) override;
    void removeAllChildren() override;
    void swapChilds(int child1, int child2) override;
    int getChildCount() const override { return m_childs.Size(); }
    int getChildCount(const char* tag) const override;
    XmlNodeRef getChild(int i) override;
    XmlConstNodeRef getChild(int i) const override;
    // The first child with the tag, or below it: tags with slashes in between.
    XmlNodeRef findChild(const char* tag) override;
    XmlConstNodeRef findChild(const char* tag) const override;
    XmlNodeRef findChildSafe(const char* tag) override;  // a new one when there is none
    XmlConstNodeRef findChildSafe(const char* tag) const override;
    const char* getContent() const override { return m_content.m_container.CStr(); }
    void setContent(const char* content) override { m_content = content; }  // line 92
    void transferContent(ndString& content) override { m_content.m_container.Swap(content.m_container); }  // line 93
    XmlNodeRef clone() const override;
    void getXML(ndString& xml, int level) const override;
    bool getXML(IFile* file, int level) const override;
    bool saveToFile(const char* fileName) const override;
    bool saveToFile(IFile* file) const override;
    void ReserveAttr(int nCount) override;
    void setAttrText(const char* key, const char* value) override;
    void removeAttr(const char* key) override;
    void removeAllAttributes() override;

    const XmlConstNodeRef& getInvalidNode() const;

private:
    __forceinline const XmlAttribute* FindAttribute(const char* key) const {  // our name
        const XmlAttribute* it = m_attributes.Begin();
        while (it != m_attributes.End() && !it->IsKey(key))
            ++it;
        return it;
    }

    ndVector<XmlNodeRef> m_childs;
    ndVector<XmlAttribute> m_attributes;
    ndString m_content;
    XmlString m_tag;
    mutable int m_refCount;
};
FC4_SIZE(CXmlNode, 0x40);

// What the XML text is put together in.
class CXmlStringBuilder {
public:
    __forceinline CXmlStringBuilder() : m_currLen(0), m_bufSize(INTERNAL_BUF_SIZE), m_buf(m_internalBuf) {
        m_internalBuf[0] = 0;
    }
    __forceinline ~CXmlStringBuilder() {
        if (m_buf != m_internalBuf)
            delete[] m_buf;
    }
    __forceinline void Clear() {
        if (m_buf != m_internalBuf)
            delete[] m_buf;
        m_buf = m_internalBuf;
        m_currLen = 0;
        m_bufSize = INTERNAL_BUF_SIZE;
        m_internalBuf[0] = 0;
    }
    CXmlStringBuilder& operator+=(const char* s);
    CXmlStringBuilder& operator+=(char c);
    void PushBack(char c);
    __forceinline void PushBack(char c, int count) {
        GrowIfNeeded(count);
        for (int i = 0; i < count; i++)
            m_buf[m_currLen + i] = c;
        m_currLen += count;
    }
    __forceinline const char* c_str() {
        GrowIfNeeded(1);
        m_buf[m_currLen] = 0;
        return m_buf;
    }
    __forceinline uint32 Size() const { return m_currLen; }

private:
    static const uint32 INTERNAL_BUF_SIZE = 512;

    __forceinline void GrowIfNeeded(uint32 count) {
        if (m_currLen + count <= m_bufSize)
            return;
        uint32 size = m_currLen + count + 0x800;
        char* buf = new char[size];
        memcpy(buf, m_buf, m_currLen);
        if (m_buf != m_internalBuf)
            delete[] m_buf;
        m_buf = buf;
        m_bufSize = size;
    }

    uint32 m_currLen;
    uint32 m_bufSize;
    char* m_buf;
    char m_internalBuf[INTERNAL_BUF_SIZE];
};
FC4_SIZE(CXmlStringBuilder, 0x210);

// With the characters XML can't have in text as entities.
void PushAndConvertToXmlString(const char* input, CXmlStringBuilder& output);
void PushAndConvertToXmlString(const char* input, ndString& output);
