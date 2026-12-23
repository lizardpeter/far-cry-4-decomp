// CReadOnlyBinaryNode: a binary node file in memory as it is stored, with a small index of its nodes built over it.
// What the game reads at run time.
#pragma once
#include "code/core/serialization/serializablenode.h"

// One node of the index, 8-byte aligned, followed by the distances from it to its children (a node can have several
// parents). It remembers where the last attribute search ended: reading isn't safe from two threads.
class CReadOnlyBinaryNode_Fake : public CReadOnlySerializableNode {
public:
    __forceinline CReadOnlyBinaryNode_Fake(const signed char* data, uint32 numChildren)
        : m_data(data), m_numChildren(numChildren), m_cacheLoopCount(0), m_cacheAttributes(nullptr) {}

    using CReadOnlySerializableNode::findChild;
    using CReadOnlySerializableNode::getChild;

    virtual SerializableNodeRef clone() const;
    virtual uint32 getChildCount() const { return m_numChildren; }
    virtual const CReadOnlyBinaryNode_Fake* getChild(uint32 childIndex) const;
    virtual const CReadOnlyBinaryNode_Fake* findChild(const CSerializationID& tag) const;
    virtual bool isTag(const CSerializationID& tag) const;
    virtual CSerializationID getTag() const;
    virtual uint32 getAttributesCount() const;
    virtual bool LoadFromFile(const char*) { return false; }
    virtual bool LoadFromFile(IFile*) { return false; }
    virtual bool SaveToFile(const char* fileName) const;
    virtual bool SaveToFile(IFile* file) const;
    virtual uint32 GetMemUsage() const;
    SERIALIZABLE_NODE_GETTERS

    __forceinline long* GetChildrenOffsets() { return (long*)(this + 1); }
    __forceinline const long* GetChildrenOffsets() const { return (const long*)(this + 1); }
    __forceinline const signed char* GetAttributes() const { return m_data + sizeof(uint32); }

    const signed char* m_data;  // the tag's id, then the attributes
    uint32 m_numChildren;

private:
    const signed char* GetAttributeData(const CSerializationID& key, uint32& attributeSize) const;

    mutable uint32 m_cacheLoopCount;
    mutable const signed char* m_cacheAttributes;
};
FC4_SIZE(CReadOnlyBinaryNode_Fake, 0x28);

class CReadOnlyBinaryNode : public CReadOnlySerializableNode {
public:
    CReadOnlyBinaryNode();
    virtual ~CReadOnlyBinaryNode();

    using CReadOnlySerializableNode::findChild;
    using CReadOnlySerializableNode::getChild;

    virtual SerializableNodeRef clone() const;
    virtual uint32 getChildCount() const;
    virtual const ISerializableNode* getChild(uint32 childIndex) const;
    virtual const ISerializableNode* findChild(const CSerializationID& tag) const;
    virtual bool isTag(const CSerializationID& tag) const;
    virtual CSerializationID getTag() const;
    virtual uint32 getAttributesCount() const;
    virtual bool SaveToFile(const char* fileName) const;
    virtual bool SaveToFile(IFile* file) const;
    virtual bool LoadFromFile(const char* fileName);
    virtual bool LoadFromFile(IFile* file);
    virtual uint32 GetMemUsage() const;
    SERIALIZABLE_NODE_GETTERS

    uint32 LoadFromBuffer(signed char* buffer, uint32 bufferSize, bool keepBuffer,
                          ndVector<CReadOnlyBinaryNode_Fake*>* extraChildList);
    signed char* GetBuffer() const;
    uint32 GetDataSize() const;

private:
    __forceinline const CReadOnlyBinaryNode_Fake* GetFakeNode() const { return m_fakeNode; }
    static void ComputeDataSizeForClone(const CReadOnlyBinaryNode_Fake* sourceFakeNode, uint32& newDataSize,
                                        uint32& numTotalNodes, bool debugStrings);
    static void CloneFakeNode(const CReadOnlyBinaryNode_Fake* sourceFakeNode, CReadOnlyBinaryNode_Fake*& destFakeNode,
                              signed char*& destBuffer, bool debugStrings);

    CReadOnlyBinaryNode_Fake* m_fakeNode;  // the root, at the start of the index
    signed char* m_dataBuffer;             // owned
    uint32 m_dataSize;
    ndVector<CReadOnlyBinaryNode_Fake*>* m_rootList;  // owned: the roots after the first, when the file has several

    friend class CReadOnlyBinaryNode_Fake;
};
FC4_SIZE(CReadOnlyBinaryNode, 0x30);
