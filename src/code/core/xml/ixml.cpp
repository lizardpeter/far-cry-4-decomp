// The original's file for these isn't known; they stand before readonlyxml.cpp's code.
#include "code/core/xml/ixml.h"

template <class Node> static __forceinline Node* AddReference(Node* node) {  // our name
    if (node)
        node->AddRef();
    return node;
}
template <class Node> static __forceinline void ReleaseReference(Node* node) {  // our name
    if (node)
        node->Release();
}

// 18005AC50 (the three copies folded)
XmlNodeRef::XmlNodeRef(const XmlNodeRef& other) : p(AddReference(other.p)) {}
XmlConstNodeRef::XmlConstNodeRef(const XmlNodeRef& other) : p(AddReference(other.p)) {}
XmlConstNodeRef::XmlConstNodeRef(const XmlConstNodeRef& other) : p(AddReference(other.p)) {}

// 18005AC80 (folded)
XmlNodeRef& XmlNodeRef::operator=(const XmlNodeRef& other) {
    AddReference(other.p);
    ReleaseReference(p);
    p = other.p;
    return *this;
}
XmlConstNodeRef& XmlConstNodeRef::operator=(const XmlNodeRef& other) {
    AddReference(other.p);
    ReleaseReference(p);
    p = other.p;
    return *this;
}
XmlConstNodeRef& XmlConstNodeRef::operator=(const XmlConstNodeRef& other) {
    AddReference(other.p);
    ReleaseReference(p);
    p = other.p;
    return *this;
}

// 18005ACC0 (folded)
XmlNodeRef::XmlNodeRef(IXmlNode* node) : p(AddReference(node)) {}
XmlConstNodeRef::XmlConstNodeRef(const IXmlNode* node) : p(AddReference(node)) {}

// 18005ACF0 (folded)
XmlNodeRef::~XmlNodeRef() { ReleaseReference(p); }
XmlConstNodeRef::~XmlConstNodeRef() { ReleaseReference(p); }

// 18005AD10 (folded)
XmlNodeRef& XmlNodeRef::operator=(IXmlNode* node) {
    AddReference(node);
    ReleaseReference(p);
    p = node;
    return *this;
}
XmlConstNodeRef& XmlConstNodeRef::operator=(const IXmlNode* node) {
    AddReference(node);
    ReleaseReference(p);
    p = node;
    return *this;
}
