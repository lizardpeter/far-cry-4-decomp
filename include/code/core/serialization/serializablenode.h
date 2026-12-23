// ISerializableNode: the tree of named nodes and typed attributes everything is saved to and loaded from. CBinaryNode,
// CBinaryNodeV2, CReadOnlyBinaryNode, CReadOnlyMergeNode, CTextNode and the XML and JSON adapters implement it.
#pragma once
#include "code/core/basic/refcounted.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/math/vector.h"
#include "code/core/serialization/serializationid.h"
#include "code/core/strings/pathid.h"

template <> __forceinline void ndVector<ndVec_tpl<float, 2>>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, ndVec_tpl<float, 2>());
}
template <> __forceinline void ndVector<ndVec_tpl<int, 2>>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, ndVec_tpl<int, 2>());
}

namespace Gear {
template <class F> class Quaternion4;
}
template <class F> class ndAngle;
template <class F> class ndAngle3;
template <class F> struct Matrix44_tpl;
class CAABBox2D;
class CAABBox;
class IFile;
class ISerializableNode;
class XmlConstNodeRef;
class XmlNodeRef;

// Every attribute type, in declaration order (the original writes the pairs out in each class). BY_VALUE types are
// passed to setAttr by value, BY_REF types by const reference.
#define SERIALIZABLE_NODE_ATTRIBUTES_1(BY_VALUE, BY_REF)                                                               \
    BY_VALUE(bool)                                                                                                     \
    BY_VALUE(char)                                                                                                     \
    BY_VALUE(unsigned char)                                                                                            \
    BY_VALUE(short)                                                                                                    \
    BY_VALUE(unsigned short)                                                                                           \
    BY_VALUE(int)                                                                                                      \
    BY_VALUE(unsigned int)                                                                                             \
    BY_VALUE(long)                                                                                                     \
    BY_VALUE(unsigned long)                                                                                            \
    BY_VALUE(uint64)                                                                                                   \
    BY_VALUE(float)                                                                                                    \
    BY_REF(ndAngle<float>)                                                                                             \
    BY_REF(ndAngle3<float>)                                                                                            \
    BY_REF(ndVec_tpl<float, 2>)                                                                                        \
    BY_REF(ndVec_tpl<int, 2>)                                                                                          \
    BY_REF(ndVec_tpl<float, 3>)                                                                                        \
    BY_REF(ndVec_tpl<int, 3>)                                                                                          \
    BY_REF(ndVec_tpl<float, 4>)                                                                                        \
    BY_REF(ndVec_tpl<int, 4>)                                                                                          \
    BY_REF(Gear::Quaternion4<float>)                                                                                   \
    BY_REF(CAABBox2D)                                                                                                  \
    BY_REF(CAABBox)                                                                                                    \
    BY_REF(Matrix44_tpl<float>)                                                                                        \
    BY_REF(ndVector<unsigned char>)                                                                                    \
    BY_REF(ndVector<signed char>)                                                                                      \
    BY_REF(ndVector<unsigned short>)                                                                                   \
    BY_REF(ndVector<short>)                                                                                            \
    BY_REF(ndVector<int>)                                                                                              \
    BY_REF(ndVector<unsigned long>)                                                                                    \
    BY_REF(ndVector<uint64>)                                                                                           \
    BY_REF(ndVector<float>)                                                                                            \
    BY_REF(ndVector<ndVec_tpl<float, 2>>)                                                                              \
    BY_REF(ndVector<ndVec_tpl<float, 3>>)                                                                              \
    BY_REF(ndVector<ndVec_tpl<int, 2>>)                                                                                \
    BY_REF(ndVector<ndVec_tpl<int, 3>>)
#define SERIALIZABLE_NODE_ATTRIBUTES_2(BY_VALUE, BY_REF)                                                               \
    BY_REF(ndStringBase<char>)                                                                                         \
    BY_VALUE(const char*)                                                                                              \
    BY_REF(CStringID)                                                                                                  \
    BY_REF(CNoCaseStringID)                                                                                            \
    BY_REF(CPathID)                                                                                                    \
    BY_REF(XmlConstNodeRef)
// The types with an Encode64 form, which only a text node encodes.
#define SERIALIZABLE_NODE_ENCODE64(BY_REF)                                                                             \
    BY_REF(ndVector<unsigned char>)                                                                                    \
    BY_REF(ndVector<unsigned short>)                                                                                   \
    BY_REF(ndVector<short>)                                                                                            \
    BY_REF(ndVector<int>)                                                                                              \
    BY_REF(ndVector<unsigned long>)                                                                                    \
    BY_REF(ndVector<uint64>)                                                                                           \
    BY_REF(ndVector<float>)
#define SERIALIZABLE_NODE_PRECISE(BY_REF)                                                                              \
    BY_REF(ndVec_tpl<float, 3>)                                                                                        \
    BY_REF(CAABBox)                                                                                                    \
    BY_REF(CAABBox2D)

#define SERIALIZABLE_SET_VALUE(...) virtual void setAttr(const CSerializationID& keyID, __VA_ARGS__ value);
#define SERIALIZABLE_SET_REF(...) virtual void setAttr(const CSerializationID& keyID, const __VA_ARGS__& value);
#define SERIALIZABLE_GET(...) virtual bool getAttr(const CSerializationID& keyID, __VA_ARGS__& value) const;
#define SERIALIZABLE_BOTH_VALUE(...) SERIALIZABLE_SET_VALUE(__VA_ARGS__) SERIALIZABLE_GET(__VA_ARGS__)
#define SERIALIZABLE_BOTH_REF(...) SERIALIZABLE_SET_REF(__VA_ARGS__) SERIALIZABLE_GET(__VA_ARGS__)
#define SERIALIZABLE_BOTH_ENCODE64(...)                                                                                \
    virtual void setAttrEncode64(const CSerializationID& keyID, const __VA_ARGS__& value);                             \
    virtual bool getAttrEncode64(const CSerializationID& keyID, __VA_ARGS__& value) const;
#define SERIALIZABLE_BOTH_PRECISE(...)                                                                                 \
    virtual void setAttrPrecise(const CSerializationID& keyID, const __VA_ARGS__& value);                              \
    virtual bool getAttrPrecise(const CSerializationID& keyID, __VA_ARGS__& value) const;

// The attribute members a node class overrides: SERIALIZABLE_NODE_TYPED_ATTRIBUTES, then
// SERIALIZABLE_NODE_ENCODED_ATTRIBUTES.
#define SERIALIZABLE_NODE_TYPED_ATTRIBUTES                                                                             \
    SERIALIZABLE_NODE_ATTRIBUTES_1(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)                                     \
    virtual const void* getAttrVectorRawDataPtr(const CSerializationID& keyID, const uint32 sizeOfElement,             \
                                                uint32& vectorSize) const;                                             \
    SERIALIZABLE_NODE_ATTRIBUTES_2(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)                                     \
    SERIALIZABLE_GET(XmlNodeRef)
#define SERIALIZABLE_NODE_ENCODED_ATTRIBUTES                                                                           \
    SERIALIZABLE_NODE_ENCODE64(SERIALIZABLE_BOTH_ENCODE64)                                                             \
    virtual void setAttrEncode64(const CSerializationID& keyID, const unsigned char* data, const uint32 size);         \
    virtual bool getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const;             \
    SERIALIZABLE_NODE_PRECISE(SERIALIZABLE_BOTH_PRECISE)

// All of them declared, for a class that defines each out of line.
#define SERIALIZABLE_NODE_DECLARE_ATTRIBUTES                                                                           \
    SERIALIZABLE_NODE_TYPED_ATTRIBUTES                                                                                 \
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint32& value);                                      \
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint32& value) const;                                      \
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint64& value);                                      \
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint64& value) const;                                      \
    SERIALIZABLE_NODE_ENCODED_ATTRIBUTES

// An attribute of N floats or integers, for the code that only copies them (our name: the original has the types).
template <int N> struct RawAttribute {
    uint32 m_values[N];
};
template <class T> struct IntrinsicAttribute;  // the types a node stores with setAttrIntrinsic (our name)
template <> struct IntrinsicAttribute<ndVec_tpl<float, 4>> { typedef RawAttribute<4> Raw; };
template <> struct IntrinsicAttribute<Gear::Quaternion4<float>> { typedef RawAttribute<4> Raw; };
template <> struct IntrinsicAttribute<Matrix44_tpl<float>> { typedef RawAttribute<16> Raw; };

// A counted reference to a node.
class SerializableNodeRef {
public:
    __forceinline SerializableNodeRef() : m_pNode(nullptr) {}
    SerializableNodeRef(ISerializableNode* node);
    SerializableNodeRef(const SerializableNodeRef& other);
    ~SerializableNodeRef();

    __forceinline ISerializableNode* GetNode() const { return m_pNode; }
    void ReleaseNode();

private:
    ISerializableNode* m_pNode;  // on Xbox 360 a holder with its own count
};
FC4_SIZE(SerializableNodeRef, 8);

// Abstract in the original; here every member is declared and the ones without a body are never called on it.
class __declspec(novtable) ISerializableNode : public CRefCounted {
public:
    virtual XmlNodeRef GetLegacyXML();
    virtual XmlConstNodeRef GetLegacyXML() const;
    virtual SerializableNodeRef clone() const;
    virtual uint32 getChildCount() const;
    virtual ISerializableNode* getChild(uint32 childIndex);
    virtual const ISerializableNode* getChild(uint32 childIndex) const;
    virtual ISerializableNode* findChild(const CSerializationID& tag);
    virtual const ISerializableNode* findChild(const CSerializationID& tag) const;
    virtual ISerializableNode* newChild(const CSerializationID& tag);
    virtual void removeChild(ISerializableNode* node);
    virtual void removeAllChildren();
    virtual bool isTag(const CSerializationID& tag) const;
    virtual CSerializationID getTag() const;
    virtual uint32 getAttributesCount() const;
    virtual void removeAttr(const CSerializationID& keyID);
    virtual void removeAllAttributes();
    virtual bool SaveToFile(const char* fileName) const;
    virtual bool SaveToFile(IFile* file) const;
    virtual bool LoadFromFile(const char* fileName);
    virtual bool LoadFromFile(IFile* file);
    virtual uint32 GetMemUsage() const;
    SERIALIZABLE_NODE_TYPED_ATTRIBUTES
    // Hexadecimal in a text node, plain numbers elsewhere.
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint32& value) { setAttr(keyID, value); }
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint32& value) const { return getAttr(keyID, value); }
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint64& value) { setAttr(keyID, value); }
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint64& value) const { return getAttr(keyID, value); }
    SERIALIZABLE_NODE_ENCODED_ATTRIBUTES
    virtual void addChild(const CSerializationID& tag, const ISerializableNode* node);
};

__forceinline SerializableNodeRef::SerializableNodeRef(ISerializableNode* node) : m_pNode(node) {
    if (m_pNode)
        m_pNode->AddRef();
}
__forceinline SerializableNodeRef::SerializableNodeRef(const SerializableNodeRef& other) : m_pNode(other.m_pNode) {
    if (m_pNode)
        m_pNode->AddRef();
}
__forceinline SerializableNodeRef::~SerializableNodeRef() {
    if (m_pNode)
        m_pNode->Release();
}

// A node that can't be edited: the setters do nothing.
class __declspec(novtable) CReadOnlySerializableNode : public ISerializableNode {
public:
#define SERIALIZABLE_IGNORE_VALUE(...) virtual void setAttr(const CSerializationID&, __VA_ARGS__) {}
#define SERIALIZABLE_IGNORE_REF(...) virtual void setAttr(const CSerializationID&, const __VA_ARGS__&) {}
#define SERIALIZABLE_IGNORE_ENCODE64(...) virtual void setAttrEncode64(const CSerializationID&, const __VA_ARGS__&) {}
#define SERIALIZABLE_IGNORE_PRECISE(...) virtual void setAttrPrecise(const CSerializationID&, const __VA_ARGS__&) {}
    virtual XmlNodeRef GetLegacyXML();
    virtual ISerializableNode* getChild(uint32) { return nullptr; }
    virtual ISerializableNode* findChild(const CSerializationID&) { return nullptr; }
    virtual ISerializableNode* newChild(const CSerializationID&) { return nullptr; }
    virtual void removeChild(ISerializableNode*) {}
    virtual void removeAllChildren() {}
    virtual void removeAttr(const CSerializationID&) {}
    virtual void removeAllAttributes() {}
    SERIALIZABLE_NODE_ATTRIBUTES_1(SERIALIZABLE_IGNORE_VALUE, SERIALIZABLE_IGNORE_REF)
    SERIALIZABLE_NODE_ATTRIBUTES_2(SERIALIZABLE_IGNORE_VALUE, SERIALIZABLE_IGNORE_REF)
    SERIALIZABLE_NODE_ENCODE64(SERIALIZABLE_IGNORE_ENCODE64)
    virtual void setAttrEncode64(const CSerializationID&, const unsigned char*, const uint32) {}
    SERIALIZABLE_NODE_PRECISE(SERIALIZABLE_IGNORE_PRECISE)
    virtual void addChild(const CSerializationID&, const ISerializableNode*) {}
};

// The attribute members such a node overrides.
#define SERIALIZABLE_GET_ENCODE64(...)                                                                                 \
    virtual bool getAttrEncode64(const CSerializationID& keyID, __VA_ARGS__& value) const;
#define SERIALIZABLE_GET_PRECISE(...)                                                                                  \
    virtual bool getAttrPrecise(const CSerializationID& keyID, __VA_ARGS__& value) const;
#define SERIALIZABLE_NODE_GETTERS                                                                                      \
    SERIALIZABLE_NODE_ATTRIBUTES_1(SERIALIZABLE_GET, SERIALIZABLE_GET)                                                 \
    virtual const void* getAttrVectorRawDataPtr(const CSerializationID& keyID, const uint32 sizeOfElement,             \
                                                uint32& vectorSize) const;                                             \
    SERIALIZABLE_NODE_ATTRIBUTES_2(SERIALIZABLE_GET, SERIALIZABLE_GET)                                                 \
    SERIALIZABLE_GET(XmlNodeRef)                                                                                       \
    SERIALIZABLE_NODE_ENCODE64(SERIALIZABLE_GET_ENCODE64)                                                              \
    virtual bool getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const;             \
    SERIALIZABLE_NODE_PRECISE(SERIALIZABLE_GET_PRECISE)
