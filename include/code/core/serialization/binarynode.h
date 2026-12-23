// CBinaryNode: a node tree that owns its nodes and attributes and can be edited. Saved, equal subtrees and equal
// attribute contents are stored once. docs/serialization.md describes the format.
#pragma once
#include "code/core/basic/md5.h"
#include "code/core/serialization/serializablenode.h"
#include "external/gear/container/rbtree.h"

class CBinaryNode;

// While saving: the number of each node written and the position of each attribute content, by MD5.
class CBinaryNodeSaveContext {
public:
    __forceinline CBinaryNodeSaveContext()
        : m_currentNodeID(0), m_numUniqueNodes(0), m_numChildLinks(0), m_saveAsGraph(false) {}
    __forceinline ~CBinaryNodeSaveContext() { m_digest2Value.Clear(); }

    __forceinline bool LookupNodeID(const SMD5Digest& digest, uint32& nodeID) { return LookupValue(digest, nodeID); }
    __forceinline void InsertNodeID(const SMD5Digest& digest, uint32 nodeID) { m_digest2Value.InlineReference(digest) = nodeID; }
    __forceinline bool LookupAttrPosition(const SMD5Digest& digest, uint32& position) {
        return LookupValue(digest, position);
    }
    __forceinline void InsertAttrPosition(const SMD5Digest& digest, uint32 position) {
        m_digest2Value.InlineReference(digest) = position;
    }

    __forceinline bool LookupValue(const SMD5Digest& digest, uint32& value) {
        auto found = m_digest2Value.Find(digest);
        if (found == m_digest2Value.End())
            return false;
        value = found->second;
        return true;
    }

    ndMap<SMD5Digest, uint32> m_digest2Value;
    uint32 m_currentNodeID;
    uint32 m_numUniqueNodes;
    uint32 m_numChildLinks;
    bool m_saveAsGraph;
};
FC4_SIZE(CBinaryNodeSaveContext, 0x40);

class CBinaryNodeLoadContext {
public:
    ndVector<CBinaryNode*> m_uniqueNodes;  // by number
};

class CBinaryNode : public ISerializableNode {
public:
    CBinaryNode(const CSerializationID& tag);
    CBinaryNode(const CBinaryNode& other);
    virtual ~CBinaryNode();

    virtual SerializableNodeRef clone() const;
    virtual uint32 getChildCount() const { return m_children.Size(); }
    virtual ISerializableNode* getChild(uint32 childIndex) { return m_children[childIndex]; }
    virtual const ISerializableNode* getChild(uint32 childIndex) const { return m_children[childIndex]; }
    virtual ISerializableNode* findChild(const CSerializationID& tag);
    virtual const ISerializableNode* findChild(const CSerializationID& tag) const;
    virtual CBinaryNode* newChild(const CSerializationID& tag);
    virtual void removeChild(ISerializableNode* node);
    virtual void removeAllChildren();
    virtual bool isTag(const CSerializationID& tag) const;
    virtual CSerializationID getTag() const;
    virtual uint32 getAttributesCount() const;
    virtual void removeAttr(const CSerializationID& keyID);
    virtual void removeAllAttributes();
    void copyAttributes(const CBinaryNode& other);
    SERIALIZABLE_NODE_TYPED_ATTRIBUTES
    SERIALIZABLE_NODE_ENCODED_ATTRIBUTES
    virtual void addChild(const CSerializationID& tag, const ISerializableNode* node);

    virtual bool SaveToFile(const char* fileName) const;
    virtual bool SaveToFile(IFile* file) const;
    bool SaveToFile(IFile* file, bool removeDuplicates) const;
    virtual bool LoadFromFile(const char* fileName);
    virtual bool LoadFromFile(IFile* file);
    virtual bool LoadBinaryPartFromFile(IFile* file);
    virtual bool AppendToFileAsChild(const char* fileName) const;
    void LoadFromBuffer(const signed char* buffer, uint32 size);
    virtual uint32 GetMemUsage() const;
    virtual void GetWrittenFileList(const ndStringBase<char>& srcfilename,
                                    ndVector<ndStringBase<char>>& filenames) const {
        filenames.InlinePushBack(srcfilename);
    }

    static uint32 GetMagicNumber();
    static __forceinline unsigned short GetCurrentVersionNumber() { return 2; }

private:
    class CAttribute {
    public:
        __forceinline explicit CAttribute(const CStringID& tag) : m_tag(tag), m_bufferSize(0), m_buffer(nullptr) {}

        __forceinline bool IsTag(const CStringID& tag) const { return m_tag == tag; }
        __forceinline const CStringID& GetTag() const { return m_tag; }
        __forceinline void SetContent(const signed char* buffer, uint32 bufferSize) {
            memcpy(GetNewBuffer(bufferSize), buffer, bufferSize);
        }
        __forceinline const signed char* GetContent(uint32& bufferSize) const {
            bufferSize = m_bufferSize;
            return GetBuffer();
        }
        __forceinline signed char* GetNewBuffer(uint32 bufferSize) {
            Delete();
            New(bufferSize);
            return const_cast<signed char*>(GetBuffer());
        }
        __forceinline void ReleaseBuffer() { Delete(); }
        __forceinline const signed char* GetBuffer() const {
            return m_bufferSize <= sizeof(m_buffer) ? (const signed char*)&m_buffer : m_buffer;
        }
        __forceinline uint32 GetBufferSize() const { return m_bufferSize; }  // our name

    private:
        // 180030210  code/core/serialization/binarynode.h:283
        __declspec(noinline) void New(uint32 bufferSize) {
            if (bufferSize > sizeof(m_buffer))
                m_buffer = (signed char*)CMemMng::NMalloc(bufferSize, 0);
            m_bufferSize = bufferSize;
        }
        // 180023430  code/core/serialization/binarynode.h:294
        __declspec(noinline) void Delete() {
            if (m_bufferSize > sizeof(m_buffer))
                CMemMng::NFree(m_buffer);
            m_buffer = nullptr;
            m_bufferSize = 0;
        }

        CStringID m_tag;
        uint32 m_bufferSize;
        signed char* m_buffer;  // the content itself when it is no larger than a pointer
    };

    __forceinline CAttribute* FindAttribute(const CStringID& tag) const {  // our name; the end when there is none
        CAttribute* i = m_attributes.m_data;
        CAttribute* end = i + m_attributes.Size();
        const CStringID id = tag;
        while (i != end && !i->IsTag(id))
            i++;
        return i;
    }
    __forceinline const CAttribute* GetExistingAttribute(const CStringID& tag) const {
        CAttribute* i = FindAttribute(tag);
        return i != m_attributes.End() ? i : nullptr;
    }
    __forceinline CAttribute* GetOrCreateAttribute(const CStringID& tag) {
        CAttribute* i = FindAttribute(tag);
        if (i != m_attributes.End())
            return i;
        m_attributes.InlinePushBack(CAttribute(tag));
        return m_attributes.End() - 1;
    }
    __forceinline const signed char* GetAttributeData(const CSerializationID& key, uint32& attributeSize) const {
        const CAttribute* attribute = GetExistingAttribute(key.GetID());
        return attribute ? attribute->GetContent(attributeSize) : nullptr;
    }

    bool LoadRootFromFile(IFile* file);
    void PrepareToSaveHeirarchy(CBinaryNodeSaveContext& saveContext) const;
    void ComputeHash(CBinaryNodeSaveContext& saveContext, SMD5Digest& digest) const;
    static void AppendStringIDToHash(CMD5Hash& hash, const CStringID& id);
    static void ComputeAttributeContentHash(CBinaryNodeSaveContext& saveContext, const CAttribute& attribute,
                                            SMD5Digest& digest);
    bool SaveToFile(IFile* file, bool debugStrings, CBinaryNodeSaveContext& saveContext) const;
    bool LoadFromFile(IFile* file, bool debugStrings, CBinaryNodeLoadContext& loadContext);
    CBinaryNode* clonePtr() const;
    void Cleanup();
    void CopyContentFrom(const CBinaryNode& other);
    uint32 GetNumNodesRecursive() const;

    template <class T> void setAttrIntrinsic(const CSerializationID& keyID, const T& value);
    template <class T> void setAttrSizeof(const CSerializationID& keyID, T value);
    template <class T> void setAttrVector(const CSerializationID& keyID, const ndVector<T>& value);
    template <class T> void setAttrCRC(const CSerializationID& keyID, const T& value);

    ndVector<CBinaryNode*> m_children;  // owned
    CSerializationID m_tag;
    ndVector<CAttribute> m_attributes;
};
FC4_SIZE(CBinaryNode, 0x40);
