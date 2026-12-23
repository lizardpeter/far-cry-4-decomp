#include "code/core/serialization/readonlybinarynode.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "code/core/serialization/binarynodeutil.h"

namespace {
__forceinline void WritePackedSize(signed char*& buffer, uint32 size) {
    if (size < eEscapeCode) {
        *buffer = (signed char)size;
        buffer++;
    } else {
        *buffer = (signed char)eLongSize;
        buffer++;
        *(uint32*)buffer = size;
        buffer += sizeof(uint32);
    }
}
__forceinline void WriteStringID(signed char*& buffer, const CStringID& id) {
    *(uint32*)buffer = id.GetUniqueID();
    buffer += sizeof(uint32);
}
__forceinline uint32 NumPackedSizeBytes(uint32 size) { return size < eEscapeCode ? 1 : 5; }  // our name
}  // namespace

// 180023B40  code/core/serialization/readonlybinarynode.cpp:80
bool CReadOnlyBinaryNode_Fake::isTag(const CSerializationID& tag) const { return getTag() == tag; }

__forceinline const signed char* CReadOnlyBinaryNode_Fake::GetAttributeData(const CSerializationID& key,
                                                                            uint32& attributeSize) const {
    return binarynodeutils::GetAttributeData(key.GetID(), attributeSize, m_cacheLoopCount, m_cacheAttributes,
                                             GetAttributes());
}

#define BINARY_NODE CReadOnlyBinaryNode_Fake
#include "code/core/serialization/binarynodecommongetters.inc.h"
#undef BINARY_NODE

// 18001F000  code/core/serialization/readonlybinarynode.cpp:225 (folded with CReadOnlyBinaryNode's)
bool CReadOnlyBinaryNode_Fake::SaveToFile(const char* fileName) const {
    IFile* file = CFileManager::GetInstance()->FileOpen(fileName, IFileSystem::EOpenAccess_Write, false);
    if (!file)
        return false;
    bool success = SaveToFile(file);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18001D7B0  code/core/serialization/readonlybinarynode.cpp:242
bool CReadOnlyBinaryNode_Fake::SaveToFile(IFile* file) const {
    if (!file)
        return false;
    clone().GetNode()->SaveToFile(file);
    return true;
}

// 1800310D0  code/core/serialization/readonlybinarynode.cpp:256  The node as a file of its own: nothing shared.
SerializableNodeRef CReadOnlyBinaryNode_Fake::clone() const {
    uint32 newDataSize, numTotalNodes;
    CReadOnlyBinaryNode::ComputeDataSizeForClone(this, newDataSize, numTotalNodes, false);
    newDataSize += 16;
    signed char* dataBuffer = (signed char*)CMemMng::NMalloc(newDataSize, 0);
    uint32 numChildLinks = numTotalNodes - 1;
    CReadOnlyBinaryNode_Fake* fakeNode = (CReadOnlyBinaryNode_Fake*)CMemMng::NMalloc(
        numTotalNodes * (uint32)sizeof(CReadOnlyBinaryNode_Fake) + numChildLinks * 8, 0);
    CReadOnlyBinaryNode* cloneNode = new CReadOnlyBinaryNode;
    cloneNode->m_fakeNode = fakeNode;
    cloneNode->m_dataBuffer = dataBuffer;
    cloneNode->m_dataSize = newDataSize;
    *(uint32*)dataBuffer = 0x4643626E;
    *(unsigned short*)(dataBuffer + 4) = 2;
    *(unsigned short*)(dataBuffer + 6) = 0;
    *(uint32*)(dataBuffer + 8) = numTotalNodes;
    *(uint32*)(dataBuffer + 12) = numChildLinks;
    dataBuffer += 16;
    CReadOnlyBinaryNode::CloneFakeNode(this, fakeNode, dataBuffer, false);
    return SerializableNodeRef(cloneNode);
}

// 180FEAE20  code/core/serialization/readonlybinarynode.cpp:318 (folded)
uint32 CReadOnlyBinaryNode_Fake::GetMemUsage() const { return 0; }

// 18001D800  code/core/serialization/readonlybinarynode.cpp:324
const CReadOnlyBinaryNode_Fake* CReadOnlyBinaryNode_Fake::getChild(uint32 childIndex) const {
    return (const CReadOnlyBinaryNode_Fake*)((const signed char*)this + GetChildrenOffsets()[childIndex]);
}

// 18001D810  code/core/serialization/readonlybinarynode.cpp:334
const CReadOnlyBinaryNode_Fake* CReadOnlyBinaryNode_Fake::findChild(const CSerializationID& tag) const {
    uint32 childCount = getChildCount();
    for (uint32 i = 0; i < childCount; i++) {
        const CReadOnlyBinaryNode_Fake* child = getChild(i);
        if (child->isTag(tag))
            return child;
    }
    return nullptr;
}

// 180026280  code/core/serialization/readonlybinarynode.cpp:349
// The id stands first even in a file with debug strings, where the string after it is what counts elsewhere.
CSerializationID CReadOnlyBinaryNode_Fake::getTag() const { return CSerializationID(*(const uint32*)m_data, nullptr); }

// 180028C20  code/core/serialization/readonlybinarynode.cpp:359
uint32 CReadOnlyBinaryNode_Fake::getAttributesCount() const {
    const signed char* attributes = GetAttributes();
    uint32 count;
    bool escapeCode;
    binarynodeutils::ReadPackedSize(attributes, count, escapeCode);
    return count;
}

// 18001D890  code/core/serialization/readonlybinarynode.cpp:439
CReadOnlyBinaryNode::CReadOnlyBinaryNode()
    : m_fakeNode(nullptr), m_dataBuffer(nullptr), m_dataSize(0), m_rootList(nullptr) {}

// 180028C40  code/core/serialization/readonlybinarynode.cpp:443
CReadOnlyBinaryNode::~CReadOnlyBinaryNode() {
    if (m_fakeNode) {
        CMemMng::NFree(m_fakeNode);
        if (m_rootList) {
            for (uint32 i = 0; i < m_rootList->Size(); i++)
                CMemMng::NFree((*m_rootList)[i]);
            if (m_rootList) {
                m_rootList->ClearAndFree();
                CMemMng::NFree(m_rootList);
            }
            m_rootList = nullptr;
        }
    }
    CMemMng::NFree(m_dataBuffer);
}

// 1800312D0  code/core/serialization/readonlybinarynode.cpp:483  Only the first root of a file with several.
SerializableNodeRef CReadOnlyBinaryNode::clone() const {
    uint32 dataSize = m_dataSize;
    signed char* buffer = (signed char*)CMemMng::NMalloc(dataSize, 0);
    memcpy(buffer, m_dataBuffer, dataSize);
    CReadOnlyBinaryNode* node = new CReadOnlyBinaryNode;
    node->LoadFromBuffer(buffer, dataSize, true, nullptr);
    return SerializableNodeRef(node);
}

// 18001F000  code/core/serialization/readonlybinarynode.cpp:497
bool CReadOnlyBinaryNode::SaveToFile(const char* fileName) const {
    IFile* file = CFileManager::GetInstance()->FileOpen(fileName, IFileSystem::EOpenAccess_Write, false);
    if (!file)
        return false;
    bool success = SaveToFile(file);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18001F070  code/core/serialization/readonlybinarynode.cpp:514
bool CReadOnlyBinaryNode::LoadFromFile(const char* fileName) {
    IFile* file = CFileManager::GetInstance()->FileOpen(
        fileName, IFileSystem::EOpenAccess_Read | IFileSystem::OpenAccess_InMemory, false);
    if (!file)
        return false;
    bool success = LoadFromFile(file);
    CFileManager::GetInstance()->FileClose(file);
    return success;
}

// 18001D8C0  code/core/serialization/readonlybinarynode.cpp:530
bool CReadOnlyBinaryNode::SaveToFile(IFile* file) const {
    if (!file)
        return false;
    file->Write(m_dataBuffer, m_dataSize);
    return true;
}

// 1800313F0  code/core/serialization/readonlybinarynode.cpp:543
// A file can hold several roots (CBinaryNode::AppendToFileAsChild): the later ones become children of the first, which
// takes a second pass, now that their number is known.
bool CReadOnlyBinaryNode::LoadFromFile(IFile* file) {
    if (!file)
        return false;
    uint32 fileSize = (uint32)file->GetSize();
    signed char* buffer = (signed char*)CMemMng::NMalloc(fileSize, 0);
    m_dataBuffer = buffer;
    m_dataSize = fileSize;
    if (file->Read(buffer, fileSize) != fileSize)
        return false;
    typedef ndVector<CReadOnlyBinaryNode_Fake*> RootList;
    RootList* rootList = new (CMemMng::NMalloc(sizeof(RootList), 0)) RootList;
    bool success = true;
    uint32 position = 0;
    do {
        uint32 size = LoadFromBuffer(m_dataBuffer + position, fileSize, position == 0, nullptr);
        success &= size != 0;
        rootList->InlinePushBack(m_fakeNode);
        if (size == 0)
            break;
        position += size;
    } while (position < fileSize);
    if (rootList->Size() > 1) {
        if (success) {
            m_rootList = rootList;
            CMemMng::NFree((*rootList)[0]);
            m_rootList->Erase(0ull);
            LoadFromBuffer(m_dataBuffer, fileSize, false, m_rootList);
            return true;
        }
        for (uint32 i = 0; i < rootList->Size() - 1; i++) {
            if ((*rootList)[i] != m_fakeNode)
                CMemMng::NFree((*rootList)[i]);
        }
    }
    rootList->ClearAndFree();
    CMemMng::NFree(rootList);
    return success;
}

// 18002BBE0  code/core/serialization/readonlybinarynode.cpp
Gear::SacPair<signed char*, uint32> AllocateFakeNodeMemory(uint32 uniqueNodeCount, uint32 childLinkCount,
                                                           uint32 extraChildCount) {
    uint32 size = (uniqueNodeCount * 5 + childLinkCount + extraChildCount) * 8;
    return Gear::SacPair<signed char*, uint32>((signed char*)CMemMng::NMalloc(size, 0), size);
}

// 180023BB0  code/core/serialization/readonlybinarynode.cpp
Gear::SacPair<const signed char*, long*> ConstructFakeNode(signed char*& nodeBuffer, const signed char* const,
                                                           const signed char* tag, const signed char*,
                                                           uint32 childCount, uint32 extraChildCount) {
    CReadOnlyBinaryNode_Fake* node = (CReadOnlyBinaryNode_Fake*)nodeBuffer;
    if (node)
        new (node) CReadOnlyBinaryNode_Fake(tag, childCount + extraChildCount);
    long* offsets = node->GetChildrenOffsets();
    nodeBuffer = (signed char*)(((uint64)(offsets + childCount) + 7) & ~7ull);
    return Gear::SacPair<const signed char*, long*>((const signed char*)node, offsets);
}

// 18002BCF0  code/core/serialization/readonlybinarynode.cpp:611  Returns the bytes used, 0 when it isn't a node file.
uint32 CReadOnlyBinaryNode::LoadFromBuffer(signed char* buffer, uint32 bufferSize, bool keepBuffer,
                                           ndVector<CReadOnlyBinaryNode_Fake*>* extraChildList) {
    if (bufferSize < 16)
        return 0;
    if (keepBuffer)
        m_dataBuffer = buffer;
    const signed char* position = buffer;
    binarynodeutils::SNodeCreationInfo info = binarynodeutils::LoadFromBuffer(
        buffer, position, extraChildList ? extraChildList->Size() : 0, AllocateFakeNodeMemory, ConstructFakeNode);
    m_fakeNode = (CReadOnlyBinaryNode_Fake*)info.pFirstNode;
    if (extraChildList) {
        // Room for these was made after all the nodes, but they are written after the root and as many links as the
        // file has: over the nodes that follow it, when there are any.
        long* offsets = m_fakeNode->GetChildrenOffsets();
        for (uint32 i = 0; i < extraChildList->Size(); i++)
            offsets[info.childLinkCount + i] = (long)((signed char*)(*extraChildList)[i] - (signed char*)m_fakeNode);
    }
    if (keepBuffer)
        m_dataSize = info.bytesWritten;
    return info.bytesWritten;
}

// 18001F0E0  code/core/serialization/readonlybinarynode.cpp:656
uint32 CReadOnlyBinaryNode::GetMemUsage() const {
    uint32 dataSize = CMemMng::NSize(m_dataBuffer);
    return CMemMng::NSize(m_fakeNode) + (uint32)sizeof(*this) + dataSize;
}

// 180028DE0  code/core/serialization/readonlybinarynode.cpp:663
void CReadOnlyBinaryNode::ComputeDataSizeForClone(const CReadOnlyBinaryNode_Fake* sourceFakeNode, uint32& newDataSize,
                                                  uint32& numTotalNodes, bool debugStrings) {
    const signed char* source = sourceFakeNode->m_data;
    uint32 nodeCount = 1;
    uint32 childCount = sourceFakeNode->getChildCount();
    CStringID id;
    binarynodeutils::ReadSerializationID(source, id, debugStrings);
    uint32 attributeCount;
    bool escapeCode;
    binarynodeutils::ReadPackedSize(source, attributeCount, escapeCode);
    uint32 size = NumPackedSizeBytes(childCount) + sizeof(uint32) + NumPackedSizeBytes(attributeCount);
    for (uint32 i = 0; i < attributeCount; i++) {
        source += sizeof(uint32);
        const signed char* content = source;
        uint32 attributeSize;
        binarynodeutils::ReadAttributeSize(content, attributeSize);
        size += sizeof(uint32) + NumPackedSizeBytes(attributeSize) + attributeSize;
        binarynodeutils::SkipAttributeSizeAndContent(source);
    }
    for (uint32 i = 0; i < childCount; i++) {
        uint32 childDataSize, childNodeCount;
        ComputeDataSizeForClone(sourceFakeNode->getChild(i), childDataSize, childNodeCount, debugStrings);
        size += childDataSize;
        nodeCount += childNodeCount;
    }
    newDataSize = size;
    numTotalNodes = nodeCount;
}

// 180028F80  code/core/serialization/readonlybinarynode.cpp:714
void CReadOnlyBinaryNode::CloneFakeNode(const CReadOnlyBinaryNode_Fake* sourceFakeNode,
                                        CReadOnlyBinaryNode_Fake*& destFakeNode, signed char*& destBuffer,
                                        bool debugStrings) {
    const signed char* source = sourceFakeNode->m_data;
    uint32 childCount = sourceFakeNode->getChildCount();
    WritePackedSize(destBuffer, childCount);
    const signed char* data = destBuffer;
    CStringID id;
    binarynodeutils::ReadSerializationID(source, id, debugStrings);
    WriteStringID(destBuffer, id);
    uint32 attributeCount;
    bool escapeCode;
    binarynodeutils::ReadPackedSize(source, attributeCount, escapeCode);
    WritePackedSize(destBuffer, attributeCount);
    for (uint32 i = 0; i < attributeCount; i++) {
        binarynodeutils::ReadSerializationID(source, id, false);
        WriteStringID(destBuffer, id);
        const signed char* content = source;
        uint32 attributeSize;
        binarynodeutils::ReadAttributeSize(content, attributeSize);
        WritePackedSize(destBuffer, attributeSize);
        memcpy(destBuffer, content, attributeSize);
        destBuffer += attributeSize;
        binarynodeutils::SkipAttributeSizeAndContent(source);
    }
    if (destFakeNode)
        new (destFakeNode) CReadOnlyBinaryNode_Fake(data, childCount);
    CReadOnlyBinaryNode_Fake* node = destFakeNode;
    long* offsets = node->GetChildrenOffsets();
    destFakeNode = (CReadOnlyBinaryNode_Fake*)(((uint64)(offsets + childCount) + 7) & ~7ull);
    for (uint32 i = 0; i < childCount; i++) {
        offsets[i] = (long)((signed char*)destFakeNode - (signed char*)node);
        CloneFakeNode(sourceFakeNode->getChild(i), destFakeNode, destBuffer, debugStrings);
    }
}

// 180592680  code/core/serialization/readonlybinarynode.cpp (folded)
signed char* CReadOnlyBinaryNode::GetBuffer() const { return m_dataBuffer; }

// 181F29810  code/core/serialization/readonlybinarynode.cpp:786 (folded)
uint32 CReadOnlyBinaryNode::GetDataSize() const { return m_dataSize; }

// 18001D8F0  code/core/serialization/readonlybinarynode.cpp:1173
uint32 CReadOnlyBinaryNode::getChildCount() const { return m_fakeNode->CReadOnlyBinaryNode_Fake::getChildCount(); }

// 18001D900  code/core/serialization/readonlybinarynode.cpp:1174
const ISerializableNode* CReadOnlyBinaryNode::getChild(uint32 childIndex) const {
    return GetFakeNode()->CReadOnlyBinaryNode_Fake::getChild(childIndex);
}

// 18001D910  code/core/serialization/readonlybinarynode.cpp:1176
const ISerializableNode* CReadOnlyBinaryNode::findChild(const CSerializationID& tag) const {
    return GetFakeNode()->CReadOnlyBinaryNode_Fake::findChild(tag);
}

// 180023C10  code/core/serialization/readonlybinarynode.cpp:1178
bool CReadOnlyBinaryNode::isTag(const CSerializationID& tag) const {
    return m_fakeNode->CReadOnlyBinaryNode_Fake::isTag(tag);
}

// 180026320  code/core/serialization/readonlybinarynode.cpp:1179
CSerializationID CReadOnlyBinaryNode::getTag() const { return m_fakeNode->CReadOnlyBinaryNode_Fake::getTag(); }

// 1800291F0  code/core/serialization/readonlybinarynode.cpp:1181
uint32 CReadOnlyBinaryNode::getAttributesCount() const {
    return m_fakeNode->CReadOnlyBinaryNode_Fake::getAttributesCount();
}

// 18002BFF0 to 1800360F0 and others  code/core/serialization/readonlybinarynode.cpp:1183 to 1262
#define GET(...)                                                                                                       \
    bool CReadOnlyBinaryNode::getAttr(const CSerializationID& keyID, __VA_ARGS__& value) const {                       \
        return m_fakeNode->CReadOnlyBinaryNode_Fake::getAttr(keyID, value);                                            \
    }
SERIALIZABLE_NODE_ATTRIBUTES_1(GET, GET)
GET(ndStringBase<char>)
GET(const char*)
GET(CStringID)
GET(CNoCaseStringID)
GET(CPathID)
GET(XmlNodeRef)

// 18001D920  code/core/serialization/readonlybinarynode.cpp:1226
const void* CReadOnlyBinaryNode::getAttrVectorRawDataPtr(const CSerializationID& keyID, const uint32 sizeOfElement,
                                                         uint32& vectorSize) const {
    return m_fakeNode->getAttrVectorRawDataPtr(keyID, sizeOfElement, vectorSize);
}

// 18002C3D0  code/core/serialization/readonlybinarynode.cpp:1251
bool CReadOnlyBinaryNode::getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const {
    return m_fakeNode->CReadOnlyBinaryNode_Fake::getAttrEncode64(keyID, data, size);
}

#define FORWARD_ENCODE64(...)                                                                                          \
    bool CReadOnlyBinaryNode::getAttrEncode64(const CSerializationID& keyID, __VA_ARGS__& value) const {               \
        return getAttr(keyID, value);                                                                                  \
    }
#define FORWARD_PRECISE(...)                                                                                           \
    bool CReadOnlyBinaryNode::getAttrPrecise(const CSerializationID& keyID, __VA_ARGS__& value) const {                \
        return getAttr(keyID, value);                                                                                  \
    }
SERIALIZABLE_NODE_ENCODE64(FORWARD_ENCODE64)
SERIALIZABLE_NODE_PRECISE(FORWARD_PRECISE)
