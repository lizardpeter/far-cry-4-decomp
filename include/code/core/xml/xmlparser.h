// XmlParser: XML text through Expat, or a binary document, to a tree.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/xml/ixml.h"

// Overloads are in the reverse of their vtable order.
class IXmlParser {
public:
    virtual ~IXmlParser() {;}  // not {}: clang would leave the derived vtable in place
    virtual XmlNodeRef parse(const char* fileName, const char* name) = 0;
    virtual XmlNodeRef parse(IFile* file, const char* name, bool) = 0;
    virtual XmlNodeRef parseBuffer(const char* buffer) = 0;
    virtual XmlNodeRef parseBuffer(const char* buffer, int length) = 0;
    virtual const char* getErrorString() const = 0;
};

class XmlParser : public IXmlParser {
public:
    DUNIA_NEW
    ~XmlParser() override;
    XmlNodeRef parse(const char* fileName, const char* name) override;
    XmlNodeRef parse(IFile* file, const char* name, bool) override;
    XmlNodeRef parseBuffer(const char* buffer) override;
    XmlNodeRef parseBuffer(const char* buffer, int length) override;
    const char* getErrorString() const override { return m_errorString.m_container.CStr(); }

    XmlNodeRef convertToReadOnly(XmlConstNodeRef node);
    XmlNodeRef loadReadOnlyBuffer(const char* buffer, int length);

private:
    ndString m_errorString;
};
FC4_SIZE(XmlParser, 0x10);

// One document's way through Expat, which may be in several pieces.
class XmlParserImp {
public:
    __forceinline XmlParserImp() : m_parser(nullptr) {}
    XmlNodeRef parse(const char* buffer, int length, ndString& errorString, bool isFinal);  // null until the final piece

protected:
    static void startElement(void* userData, const char* name, const char** atts);
    static void endElement(void* userData, const char* name);
    static void characterData(void* userData, const char* s, int length);

    void onStartElement(const char* name, const char** atts);
    void onEndElement(const char* name);
    __forceinline void onRawData(const char* data, int length);

private:
    ndVector<XmlNodeRef> m_nodeStack;
    ndVector<ndString> m_nodeContentStack;
    XmlNodeRef m_root;
    void* m_parser;
};
FC4_SIZE(XmlParserImp, 0x30);
