#include "code/core/serialization/binarynode.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "code/core/serialization/binarynodeutil.h"

// 180025A10  code/core/serialization/binarynode.cpp:54
CBinaryNode::CBinaryNode(const CSerializationID& tag) : m_tag(tag) {}

// 180038C50  code/core/serialization/binarynode.cpp:62
CBinaryNode::CBinaryNode(const CBinaryNode& other) : m_tag(other.m_tag) {
    m_attributes.Reserve(other.getAttributesCount());
    m_children.Reserve(other.getChildCount());
    CopyContentFrom(other);
}

// 180027F10  code/core/serialization/binarynode.cpp:70
CBinaryNode::~CBinaryNode() { Cleanup(); }

// 180039F60  code/core/serialization/binarynode.cpp:85
SerializableNodeRef CBinaryNode::clone() const { return SerializableNodeRef(new CBinaryNode(*this)); }

// 180038CF0  code/core/serialization/binarynode.cpp:90
CBinaryNode* CBinaryNode::clonePtr() const { return new CBinaryNode(*this); }

// 180025A60  code/core/serialization/binarynode.cpp:95
ISerializableNode* CBinaryNode::findChild(const CSerializationID& tag) {
    for (CBinaryNode** i = m_children.Begin(); i != m_children.End(); i++) {
        if ((*i)->isTag(tag))
            return *i;
    }
    return nullptr;
}

// 180025A60  code/core/serialization/binarynode.cpp (folded with the other)
const ISerializableNode* CBinaryNode::findChild(const CSerializationID& tag) const {
    for (CBinaryNode* const* i = m_children.Begin(); i != m_children.End(); i++) {
        if ((*i)->isTag(tag))
            return *i;
    }
    return nullptr;
}

// 1800302B0  code/core/serialization/binarynode.cpp:119
CBinaryNode* CBinaryNode::newChild(const CSerializationID& tag) {
    CBinaryNode* node = new CBinaryNode(tag);
    m_children.InlinePushBack(node);
    return node;
}

// 180025AE0  code/core/serialization/binarynode.cpp:126  Deletes the child.
void CBinaryNode::removeChild(ISerializableNode* node) {
    for (CBinaryNode** i = m_children.Begin(); i != m_children.End(); i++) {
        if (*i == node) {
            delete node;
            ndVector<CBinaryNode*>::CodeNative(m_children).LessItemsCopy((unsigned char*)i, 1);
            return;
        }
    }
}

// 180025BA0  code/core/serialization/binarynode.cpp:137
void CBinaryNode::removeAllChildren() {
    for (CBinaryNode **i = m_children.Begin(), **end = m_children.End(); i != end; i++)
        delete *i;
    m_children.ClearAndFree();
}

// 180685B20  code/core/serialization/binarynode.cpp:146 (folded)
uint32 CBinaryNode::getAttributesCount() const { return m_attributes.Size(); }

// 180025C00  code/core/serialization/binarynode.cpp:151
void CBinaryNode::removeAttr(const CSerializationID& keyID) {
    CAttribute* i = FindAttribute(keyID.GetID());
    if (i != m_attributes.End())  // its buffer isn't freed
        ndVector<CAttribute>::CodeObject(m_attributes).LessItemsCopy((unsigned char*)i, 1);
}

// 180025C80  code/core/serialization/binarynode.cpp:160  The attributes' buffers aren't freed.
void CBinaryNode::removeAllAttributes() { m_attributes.ClearAndFree(); }

// 180034C50  code/core/serialization/binarynode.cpp:165
void CBinaryNode::copyAttributes(const CBinaryNode& other) {
    uint32 total = other.m_attributes.Size() + m_attributes.Size();
    m_attributes.Reserve(total);
    for (const CAttribute *i = other.m_attributes.Begin(), *end = other.m_attributes.End(); i != end; i++) {
        uint32 size;
        const signed char* content = i->GetContent(size);
        GetOrCreateAttribute(i->GetTag())->SetContent(content, size);
    }
}

// 180023680  code/core/serialization/binarynode.cpp
bool CBinaryNode::isTag(const CSerializationID& tag) const { return m_tag == tag; }

// 18001EC70  code/core/serialization/binarynode.cpp
CSerializationID CBinaryNode::getTag() const { return m_tag; }

// 18001D5E0  code/core/serialization/binarynode.cpp:217
uint32 CBinaryNode::GetMagicNumber() { return 0x4643626E; }  // "nbCF"

// 18001EA80  code/core/serialization/binarynode.cpp:233
bool CBinaryNode::SaveToFile(const char* fileName) const {
    IFile* file = CFileManager::GetInstance()->FileOpen(
        fileName, IFileSystem::EOpenAccess_Write | IFileSystem::OpenAccess_SequentialWrite, false);
    if (!file)
        return false;
    bool success = SaveToFile(file);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18003EB20  code/core/serialization/binarynode.cpp:250
bool CBinaryNode::AppendToFileAsChild(const char* fileName) const {
    IFile* file = CFileManager::GetInstance()->FileOpen(
        fileName, IFileSystem::EOpenAccess_Write | IFileSystem::EOpenAccess_WriteAppend, false);
    if (!file)
        return false;
    file->Seek(0, IFileSystem::ESeekMoveMode_End);
    bool success = SaveToFile(file, true);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18001EAF0  code/core/serialization/binarynode.cpp:266
bool CBinaryNode::LoadFromFile(const char* fileName) {
    IFile* file = CFileManager::GetInstance()->FileOpen(
        fileName, IFileSystem::EOpenAccess_Read | IFileSystem::OpenAccess_InMemory, false);
    if (!file)
        return false;
    bool success = LoadFromFile(file);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18001D5F0  code/core/serialization/binarynode.cpp:289
void CBinaryNode::LoadFromBuffer(const signed char* buffer, uint32 size) {
    if (size >= 12) {
        CMemoryBufferFile file(buffer, size, CMemoryBufferFile::ReadOnly, CMemoryBufferFile::DoesntOwnBuffer);
        LoadFromFile(&file);
    }
}

// 18003B8F0  code/core/serialization/binarynode.cpp:304  Numbers the nodes as saving will reach them.
void CBinaryNode::PrepareToSaveHeirarchy(CBinaryNodeSaveContext& saveContext) const {
    SMD5Digest digest;
    ComputeHash(saveContext, digest);
    uint32 nodeID;
    if (saveContext.LookupNodeID(digest, nodeID))
        return;
    saveContext.InsertNodeID(digest, saveContext.m_numUniqueNodes++);
    uint32 childCount = m_children.Size();
    saveContext.m_numChildLinks += childCount;
    for (uint32 i = 0; i < childCount; i++)
        m_children[i]->PrepareToSaveHeirarchy(saveContext);
    saveContext.m_saveAsGraph = true;
}

// 18003E350  code/core/serialization/binarynode.cpp:360
bool CBinaryNode::SaveToFile(IFile* file, bool removeDuplicates) const {
    long long start = file->Seek(0, IFileSystem::ESeekMoveMode_Cur);
    uint32 magic = 0;  // written last, so that a file cut short isn't taken for a good one
    bool success = file->Write(&magic, sizeof(magic)) == sizeof(magic);
    unsigned short version = GetCurrentVersionNumber();
    success &= file->Write(&version, sizeof(version)) == sizeof(version);
    unsigned short flags = 0;
    success &= file->Write(&flags, sizeof(flags)) == sizeof(flags);
    {
        CBinaryNodeSaveContext saveContext;
        if (removeDuplicates) {
            PrepareToSaveHeirarchy(saveContext);
        } else {
            saveContext.m_numUniqueNodes = GetNumNodesRecursive();
            saveContext.m_numChildLinks = saveContext.m_numUniqueNodes - 1;
        }
        uint32 numUniqueNodes = saveContext.m_numUniqueNodes;
        success &= file->Write(&numUniqueNodes, sizeof(numUniqueNodes)) == sizeof(numUniqueNodes);
        uint32 numChildLinks = saveContext.m_numChildLinks;
        success &= file->Write(&numChildLinks, sizeof(numChildLinks)) == sizeof(numChildLinks);
        success &= SaveToFile(file, false, saveContext);
    }
    file->Seek(start, IFileSystem::ESeekMoveMode_Begin);
    magic = GetMagicNumber();
    success &= file->Write(&magic, sizeof(magic)) == sizeof(magic);
    file->Seek(0, IFileSystem::ESeekMoveMode_End);
    return success;
}

// 18003E5F0  code/core/serialization/binarynode.cpp:442
bool CBinaryNode::SaveToFile(IFile* file) const { return SaveToFile(file, true); }

// 18003BA90  code/core/serialization/binarynode.cpp:451
// What AppendToFileAsChild added after the root becomes further children of it.
bool CBinaryNode::LoadFromFile(IFile* file) {
    long long size = file->GetSize();
    if (!LoadRootFromFile(file))
        return false;
    while (file->GetCurrentPosition() != size) {
        CBinaryNode* child = static_cast<CBinaryNode*>(newChild(CSerializationID(0x8B7B90EF, "newchild")));
        if (!child->LoadRootFromFile(file))
            return false;
    }
    return true;
}

// 18003BC70  code/core/serialization/binarynode.cpp:469
bool CBinaryNode::LoadBinaryPartFromFile(IFile* file) { return LoadRootFromFile(file); }

// 180039FC0  code/core/serialization/binarynode.cpp:474
bool CBinaryNode::LoadRootFromFile(IFile* file) {
    uint32 magic = 0;
    bool success = file->Read(&magic, sizeof(magic)) == sizeof(magic);
    if (magic != GetMagicNumber())
        return false;
    unsigned short version = 0;
    success &= file->Read(&version, sizeof(version)) == sizeof(version);
    if (version != GetCurrentVersionNumber())
        return false;
    unsigned short flags = 0;
    success &= file->Read(&flags, sizeof(flags)) == sizeof(flags);
    bool debugStrings = (flags & 1) != 0;
    uint32 count;  // of unique nodes, then of links to children: only the read-only node needs them
    success &= file->Read(&count, sizeof(count)) == sizeof(count);
    success &= file->Read(&count, sizeof(count)) == sizeof(count);
    CBinaryNodeLoadContext loadContext;
    success &= LoadFromFile(file, debugStrings, loadContext);
    return success;
}

__forceinline void CBinaryNode::AppendStringIDToHash(CMD5Hash& hash, const CStringID& id) {
    uint32 value = id.GetUniqueID();
    hash.Append((const unsigned char*)&value, sizeof(value));
}

__forceinline void CBinaryNode::ComputeAttributeContentHash(CBinaryNodeSaveContext&, const CAttribute& attribute,
                                                            SMD5Digest& digest) {
    uint32 size;
    const signed char* content = attribute.GetContent(size);
    CMD5Hash hash;
    hash.Append((const unsigned char*)"@@@:", 4);
    hash.Append((const unsigned char*)content, size);
    hash.Finish(digest);
}

// 1800234C0  code/core/serialization/binarynode.cpp:546
void CBinaryNode::ComputeHash(CBinaryNodeSaveContext& saveContext, SMD5Digest& digest) const {
    CMD5Hash hash;
    AppendStringIDToHash(hash, m_tag.GetID());
    uint32 attributeCount = m_attributes.Size();
    hash.Append((const unsigned char*)&attributeCount, sizeof(attributeCount));
    for (uint32 i = 0; i < attributeCount; i++) {
        const CAttribute& attribute = m_attributes[i];
        AppendStringIDToHash(hash, attribute.GetTag());
        SMD5Digest contentDigest;
        ComputeAttributeContentHash(saveContext, attribute, contentDigest);
        hash.Append(contentDigest.m_digest, sizeof(contentDigest));
    }
    uint32 childCount = m_children.Size();
    hash.Append((const unsigned char*)&childCount, sizeof(childCount));
    for (uint32 i = 0; i < childCount; i++) {
        SMD5Digest childDigest;
        m_children[i]->ComputeHash(saveContext, childDigest);
        hash.Append(childDigest.m_digest, sizeof(childDigest));
    }
    hash.Finish(digest);
}

// 18003BC80  code/core/serialization/binarynode.cpp:578
bool CBinaryNode::SaveToFile(IFile* file, bool debugStrings, CBinaryNodeSaveContext& saveContext) const {
    if (saveContext.m_saveAsGraph) {
        SMD5Digest digest;
        ComputeHash(saveContext, digest);
        uint32 nodeID;
        if (saveContext.LookupNodeID(digest, nodeID) && nodeID < saveContext.m_currentNodeID)
            return CBinaryNodeUtils::WriteEscapeCode(file, nodeID);
    }
    saveContext.m_currentNodeID++;
    uint32 childCount = m_children.Size();
    bool success = CBinaryNodeUtils::WritePackedSize(file, childCount);
    success &= CBinaryNodeUtils::WriteStringID(file, m_tag.GetID(), debugStrings);
    uint32 attributeCount = m_attributes.Size();
    success &= CBinaryNodeUtils::WritePackedSize(file, attributeCount);
    for (uint32 i = 0; i < attributeCount; i++) {
        const CAttribute& attribute = m_attributes[i];
        success &= CBinaryNodeUtils::WriteStringID(file, attribute.GetTag(), false);
        uint32 size;
        const signed char* content = attribute.GetContent(size);
        if (saveContext.m_saveAsGraph && size >= 8) {
            uint32 position = (uint32)file->Seek(0, IFileSystem::ESeekMoveMode_Cur);
            SMD5Digest digest;
            ComputeAttributeContentHash(saveContext, attribute, digest);
            uint32 previousPosition;
            if (saveContext.LookupAttrPosition(digest, previousPosition)) {
                success &= CBinaryNodeUtils::WriteEscapeCode(file, position - previousPosition);
                continue;
            }
            saveContext.InsertAttrPosition(digest, position);
        }
        success &= CBinaryNodeUtils::WritePackedSize(file, size);
        success &= file->Write(content, size) == size;
    }
    for (uint32 i = 0; i < childCount; i++)
        success &= m_children[i]->SaveToFile(file, debugStrings, saveContext);
    return success;
}

// 180038D40  code/core/serialization/binarynode.cpp:675
bool CBinaryNode::LoadFromFile(IFile* file, bool debugStrings, CBinaryNodeLoadContext& loadContext) {
    uint32 childCount;
    bool escapeCode;
    bool success = CBinaryNodeUtils::ReadPackedSize(file, childCount, escapeCode);
    if (escapeCode) {
        const CBinaryNode* node = loadContext.m_uniqueNodes[childCount];
        m_tag = node->m_tag;
        CopyContentFrom(*node);
        return success;
    }
    success &= CBinaryNodeUtils::ReadSerializationID(file, m_tag, debugStrings);
    loadContext.m_uniqueNodes.InlinePushBack(this);
    uint32 attributeCount;
    success &= CBinaryNodeUtils::ReadPackedSize(file, attributeCount, escapeCode);
    m_attributes.Reserve((uint32)(m_attributes.Size() + attributeCount));
    for (uint32 i = 0; i < attributeCount; i++) {
        uint32 id;
        success &= file->Read(&id, sizeof(id)) == sizeof(id);
        long long position = file->Seek(0, IFileSystem::ESeekMoveMode_Cur);
        uint32 size;
        success &= CBinaryNodeUtils::ReadPackedSize(file, size, escapeCode);
        if (escapeCode) {
            long long previousPosition = position - size;
            success &= file->Seek(previousPosition, IFileSystem::ESeekMoveMode_Begin) == previousPosition;
            success &= CBinaryNodeUtils::ReadPackedSize(file, size, escapeCode);
            signed char* buffer = GetOrCreateAttribute(CStringID(id))->GetNewBuffer(size);
            success &= file->Read(buffer, size) == size;
            success &= file->Seek(position, IFileSystem::ESeekMoveMode_Begin) == position;
            uint32 distance;
            success &= CBinaryNodeUtils::ReadPackedSize(file, distance, escapeCode);
        } else {
            signed char* buffer = GetOrCreateAttribute(CStringID(id))->GetNewBuffer(size);
            success &= file->Read(buffer, size) == size;
        }
    }
    m_children.Reserve((uint32)(m_children.Size() + childCount));
    for (uint32 i = 0; i < childCount; i++) {
        CBinaryNode* child = static_cast<CBinaryNode*>(newChild(CSerializationID(0x8B7B90EF, "newchild")));
        success &= child->LoadFromFile(file, debugStrings, loadContext);
    }
    return success;
}

// 180025C90  code/core/serialization/binarynode.cpp:765
uint32 CBinaryNode::GetMemUsage() const {
    uint32 size = sizeof(*this) + m_attributes.Size() * sizeof(CAttribute);
    for (const CAttribute* i = m_attributes.Begin(); i != m_attributes.End(); i++)
        size += i->GetBufferSize();  // counted even when it is in the attribute
    size += m_children.Size() * sizeof(CBinaryNode*);
    for (CBinaryNode* const* i = m_children.Begin(); i != m_children.End(); i++)
        size += (*i)->GetMemUsage();
    return size;
}

// 180025D10  code/core/serialization/binarynode.cpp:788
uint32 CBinaryNode::GetNumNodesRecursive() const {
    uint32 count = 1;
    for (CBinaryNode* const* i = m_children.Begin(); i != m_children.End(); i++)
        count += (*i)->GetNumNodesRecursive();
    return count;
}

// 180025D60  code/core/serialization/binarynode.cpp:801
void CBinaryNode::Cleanup() {
    for (CAttribute *i = m_attributes.Begin(), *end = m_attributes.End(); i != end; i++)
        i->ReleaseBuffer();
    removeAllChildren();
}

// 180034E30  code/core/serialization/binarynode.cpp:812  Adds to what is there.
void CBinaryNode::CopyContentFrom(const CBinaryNode& other) {
    copyAttributes(other);
    uint32 total = other.m_children.Size() + m_children.Size();
    CBinaryNode* const* i = other.m_children.Begin();
    CBinaryNode* const* end = other.m_children.End();
    m_children.Reserve(total);
    for (; i != end; i++)
        m_children.InlinePushBack((*i)->clonePtr());
}

// 180036CA0 (Matrix44_tpl<float>) and others  code/core/serialization/binarynode.cpp:838
template <class T>
__declspec(noinline) void CBinaryNode::setAttrIntrinsic(const CSerializationID& keyID, const T& value) {
    const auto copy = (const typename IntrinsicAttribute<T>::Raw&)value;
    GetOrCreateAttribute(keyID.GetID())->SetContent((const signed char*)&copy, sizeof(copy));
}

// 1800367E0 (float) and others  code/core/serialization/binarynode.cpp:846
template <class T>
__declspec(noinline) void CBinaryNode::setAttrSizeof(const CSerializationID& keyID, T value) {
    *(T*)GetOrCreateAttribute(keyID.GetID())->GetNewBuffer(sizeof(T)) = value;
}

// 1800371C0 (float) and others  code/core/serialization/binarynode.cpp:855  The count, then the elements.
template <class T>
__declspec(noinline) void CBinaryNode::setAttrVector(const CSerializationID& keyID, const ndVector<T>& value) {
    uint32 count = value.Size();
    signed char* buffer = GetOrCreateAttribute(keyID.GetID())->GetNewBuffer(sizeof(uint32) + count * sizeof(T));
    *(uint32*)buffer = count;
    T* to = (T*)(buffer + sizeof(uint32));
    for (uint32 i = 0; i < count; i++)
        to[i] = value[i];
}

// 180037860 (CNoCaseStringID), 180037900 (CPathID)  code/core/serialization/binarynode.cpp:883
template <class T>
__declspec(noinline) void CBinaryNode::setAttrCRC(const CSerializationID& keyID, const T& value) {
    auto id = value.GetUniqueID();
    *(decltype(id)*)GetOrCreateAttribute(keyID.GetID())->GetNewBuffer(sizeof(id)) = id;
}

#define BINARY_NODE CBinaryNode
#include "code/core/serialization/binarynodecommonsetters.inc.h"
#include "code/core/serialization/binarynodecommongetters.inc.h"
#undef BINARY_NODE

// 180035500  code/core/serialization/binarynode.cpp:921
void CBinaryNode::setAttr(const CSerializationID& keyID, const ndStringBase<char>& value) {
    uint32 length = (uint32)value.m_container.Length();
    const char* string = value.m_container.CStr();
    GetOrCreateAttribute(keyID.GetID())->SetContent((const signed char*)string, length + 1);
}

// 1800355F0  code/core/serialization/binarynode.cpp:925
void CBinaryNode::setAttr(const CSerializationID& keyID, const char* value) {
    GetOrCreateAttribute(keyID.GetID())->SetContent((const signed char*)value, (uint32)strlen(value) + 1);
}

// 1800356C0  code/core/serialization/binarynode.cpp:930  Nothing to encode: the bytes as they are.
void CBinaryNode::setAttrEncode64(const CSerializationID& keyID, const unsigned char* data, const uint32 size) {
    GetOrCreateAttribute(keyID.GetID())->SetContent((const signed char*)data, size);
}

// 180039810  code/core/serialization/binarynode.cpp:937  Copies the node, which has to be a CBinaryNode.
void CBinaryNode::addChild(const CSerializationID& tag, const ISerializableNode* node) {
    CBinaryNode* child = static_cast<const CBinaryNode*>(node)->clonePtr();
    child->m_tag = tag;
    m_children.InlinePushBack(child);
}
