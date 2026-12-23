// IXmlNode and the references to one (partial: the interface, without the typed attribute helpers).
#pragma once
#include "code/core/containers/string.h"
#include "code/core/mem/dunianew.h"

class IFile;
class IXmlNode;

// Counted references. A node counts for its whole document (CReadOnlyXmlNode) or for itself (CXmlNode).
class XmlNodeRef {
public:
    XmlNodeRef(IXmlNode* node);
    XmlNodeRef(const XmlNodeRef& other);
    ~XmlNodeRef();
    XmlNodeRef& operator=(IXmlNode* node);
    XmlNodeRef& operator=(const XmlNodeRef& other);

    IXmlNode* p;
};
FC4_SIZE(XmlNodeRef, 8);

class XmlConstNodeRef {
public:
    XmlConstNodeRef(const IXmlNode* node);
    XmlConstNodeRef(const XmlNodeRef& other);
    XmlConstNodeRef(const XmlConstNodeRef& other);
    ~XmlConstNodeRef();
    XmlConstNodeRef& operator=(const IXmlNode* node);
    XmlConstNodeRef& operator=(const XmlNodeRef& other);
    XmlConstNodeRef& operator=(const XmlConstNodeRef& other);

    const IXmlNode* p;
};
FC4_SIZE(XmlConstNodeRef, 8);

class __declspec(novtable) IXmlNode {
public:
    virtual ~IXmlNode() {}
    virtual uint32 SizeOf() const = 0;
    virtual void AddRef() const = 0;
    virtual void Release() const = 0;
    virtual const char* getTag() const = 0;
    virtual void setTag(const char* tag) = 0;
    virtual bool isTag(const char* tag) const = 0;
    virtual void copyAttributes(XmlConstNodeRef fromNode) = 0;
    virtual const char* getAttr(const char* key) const = 0;
    virtual const char* getAttr(int index) const = 0;
    virtual int getAttrCount() const = 0;
    virtual const char* getAttrTag(int index) const = 0;
    virtual bool haveAttr(const char* key) const = 0;
    virtual void addChild(XmlNodeRef node) = 0;
    virtual void replaceChild(int index, XmlNodeRef node) = 0;
    virtual XmlNodeRef newChild(const char* tag) = 0;
    virtual void removeChild(XmlNodeRef node) = 0;
    virtual void removeAllChildren() = 0;
    virtual void swapChilds(int a, int b) = 0;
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
};
