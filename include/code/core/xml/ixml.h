// IXmlNode, the XML tree's interface, and its counted references (partial: the typed attribute functions are declared as
// far as the nomad objects use them).
#pragma once
#include "code/core/mem/dunianew.h"
#include "code/core/containers/string.h"

class IFile;
class IXmlNode;
class XmlConstNodeRef;

class XmlNodeRef {
public:
    __forceinline XmlNodeRef() : p(nullptr) {}
    XmlNodeRef(IXmlNode* node);
    XmlNodeRef(const XmlNodeRef& other);
    ~XmlNodeRef();
    XmlNodeRef& operator=(const XmlNodeRef& other);

    XmlNodeRef& operator=(IXmlNode* node);
    __forceinline operator IXmlNode*() const { return p; }
    __forceinline IXmlNode* operator->() const { return p; }
    __forceinline IXmlNode* GetNode() const { return p; }

    IXmlNode* p;
};
FC4_SIZE(XmlNodeRef, 8);

class XmlConstNodeRef {
public:
    __forceinline XmlConstNodeRef() : p(nullptr) {}
    XmlConstNodeRef(const IXmlNode* node);
    XmlConstNodeRef(const XmlConstNodeRef& other);
    XmlConstNodeRef(const XmlNodeRef& other);
    ~XmlConstNodeRef();
    XmlConstNodeRef& operator=(const XmlConstNodeRef& other);

    XmlConstNodeRef& operator=(const IXmlNode* node);
    XmlConstNodeRef& operator=(const XmlNodeRef& other);
    __forceinline operator const IXmlNode*() const { return p; }
    __forceinline const IXmlNode* operator->() const { return p; }
    __forceinline const IXmlNode* GetNode() const { return p; }

    const IXmlNode* p;
};
FC4_SIZE(XmlConstNodeRef, 8);

// Overloads are in the reverse of their vtable order, as MSVC lays them out.
class IXmlNode {
public:
    virtual ~IXmlNode() {;}  // restore the base vtable on destruction
    virtual uint32 SizeOf() const = 0;
    virtual void AddRef() const = 0;
    virtual void Release() const = 0;
    virtual const char* getTag() const = 0;
    virtual void setTag(const char* tag) = 0;
    virtual bool isTag(const char* tag) const = 0;
    virtual void copyAttributes(XmlConstNodeRef fromNode) = 0;
    virtual const char* getAttr(const char* key) const = 0;
    virtual const char* getAttr(int index) const = 0;
    virtual int getAttrCount() const = 0;  // our name: folded in the PC build, absent on Xbox 360
    virtual const char* getAttrTag(int index) const = 0;
    virtual bool haveAttr(const char* key) const = 0;
    virtual void addChild(XmlNodeRef node) = 0;
    virtual void replaceChild(int index, XmlNodeRef node) = 0;
    virtual XmlNodeRef newChild(const char* tag) = 0;
    virtual void removeChild(XmlNodeRef node) = 0;
    virtual void removeAllChildren() = 0;
    virtual void swapChilds(int index1, int index2) = 0;
    virtual int getChildCount() const = 0;
    virtual int getChildCount(const char* tag) const = 0;
    virtual XmlNodeRef getChild(int index) = 0;
    virtual XmlConstNodeRef getChild(int index) const = 0;
    virtual XmlNodeRef findChild(const char* tag) = 0;
    virtual XmlConstNodeRef findChild(const char* tag) const = 0;
    virtual XmlNodeRef findChildSafe(const char* tag) = 0;
    virtual XmlConstNodeRef findChildSafe(const char* tag) const = 0;
    virtual const char* getContent() const = 0;
    virtual void setContent(const char* content) = 0;
    virtual void transferContent(ndStringBase<char>& content) = 0;
    virtual XmlNodeRef clone() const = 0;
    virtual void getXML(ndStringBase<char>& xml, int level) const = 0;
    virtual bool getXML(IFile* file, int level) const = 0;
    virtual bool saveToFile(const char* fileName) const = 0;
    virtual bool saveToFile(IFile* file) const = 0;
    virtual void ReserveAttr(int count) = 0;
    virtual void setAttrText(const char* key, const char* value) = 0;
    virtual void removeAttr(const char* key) = 0;
    virtual void removeAllAttributes() = 0;

    __forceinline void setAttr(const char* key, const char* value) { setAttrText(key, value); }
    template <class T> void setAttr(const char* key, const T& value);
};

IXmlNode* CreateXmlNode(const char* tag);
