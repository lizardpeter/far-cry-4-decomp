// ISerializableNode: the tree of named nodes and typed attributes everything is saved to and loaded from. CBinaryNode,
// CBinaryNodeV2, CReadOnlyBinaryNode, CReadOnlyMergeNode, CTextNode and the XML and JSON adapters implement it.
#pragma once
#include "code/core/basic/refcounted.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/math/vector.h"
#include "code/core/serialization/serializationid.h"
#include "code/core/strings/pathid.h"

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

// The attribute members of a node class.
#define SERIALIZABLE_NODE_DECLARE_ATTRIBUTES                                                                           \
    SERIALIZABLE_NODE_ATTRIBUTES_1(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)                                     \
    virtual const void* getAttrVectorRawDataPtr(const CSerializationID& keyID, const uint32 sizeOfElement,             \
                                                uint32& vectorSize) const;                                             \
    SERIALIZABLE_NODE_ATTRIBUTES_2(SERIALIZABLE_BOTH_VALUE, SERIALIZABLE_BOTH_REF)                                     \
    SERIALIZABLE_GET(XmlNodeRef)                                                                                       \
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint32& value);                                      \
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint32& value) const;                                      \
    virtual void setAttr_Hex(const CSerializationID& keyID, const uint64& value);                                      \
    virtual bool getAttr_Hex(const CSerializationID& keyID, uint64& value) const;                                      \
    SERIALIZABLE_NODE_ENCODE64(SERIALIZABLE_BOTH_ENCODE64)                                                             \
    virtual void setAttrEncode64(const CSerializationID& keyID, const unsigned char* data, const uint32 size);         \
    virtual bool getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const;             \
    SERIALIZABLE_NODE_PRECISE(SERIALIZABLE_BOTH_PRECISE)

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
    SERIALIZABLE_NODE_DECLARE_ATTRIBUTES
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
