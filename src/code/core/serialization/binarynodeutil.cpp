#include "code/core/serialization/binarynodeutil.h"

// 180025E80  code/core/serialization/binarynodeutil.cpp:8
bool CBinaryNodeUtils::WriteEscapeCode(IFile* file, uint32 escapeValue) {
    unsigned char code = eEscapeCode;
    bool success = file->Write(&code, sizeof(code)) == sizeof(code);
    success &= file->Write(&escapeValue, sizeof(escapeValue)) == sizeof(escapeValue);
    return success;
}

// 180025EF0  code/core/serialization/binarynodeutil.cpp:24
bool CBinaryNodeUtils::WritePackedSize(IFile* file, uint32 size) {
    if (size < eEscapeCode) {
        unsigned char byteSize = (unsigned char)size;
        return file->Write(&byteSize, sizeof(byteSize)) == sizeof(byteSize);
    }
    unsigned char code = eLongSize;
    bool success = file->Write(&code, sizeof(code)) == sizeof(code);
    success &= file->Write(&size, sizeof(size)) == sizeof(size);
    return success;
}

// 180025F80  code/core/serialization/binarynodeutil.cpp:99
bool CBinaryNodeUtils::ReadSerializationID(IFile* file, CSerializationID& serializationID, bool debugStrings) {
    uint32 id;
    bool success = file->Read(&id, sizeof(id)) == sizeof(id);
    if (debugStrings) {
        uint32 length;
        success &= file->Read(&length, sizeof(length)) == sizeof(length);
        char string[512];
        if (length < sizeof(string)) {
            success &= file->Read(string, length) == length;
            string[length] = 0;
            // The string decides, whatever the stored id is.
            serializationID.m_id = CStringID(string);
            serializationID.m_idString = nullptr;
            return success;
        }
        file->Seek(length, IFileSystem::ESeekMoveMode_Cur);
    }
    serializationID.m_id = CStringID(id);
    serializationID.m_idString = nullptr;
    return success;
}

// 180028020  code/core/serialization/binarynodeutil.cpp:160
void binarynodeutils::ReadSerializationID(const signed char*& buffer, CStringID& serializationID, bool debugStrings) {
    uint32 id = ReadValue<uint32>(buffer);
    if (debugStrings) {
        uint32 length = ReadValue<uint32>(buffer);
        char string[512];
        if (length < sizeof(string)) {
            memcpy(string, buffer, length);
            buffer += length;
            string[length] = 0;
            serializationID = CStringID(string);
            return;
        }
        buffer += length;
    }
    serializationID = CStringID(id);
}

// 1800280F0  code/core/serialization/binarynodeutil.cpp:230  Returns the content; `attribute` moves to what follows.
const signed char* binarynodeutils::SkipAttributeSizeAndContent(const signed char*& attribute, uint32& attributeSize) {
    const signed char* start = attribute;
    unsigned char byteSize = ReadValue<unsigned char>(attribute);
    if (byteSize < eEscapeCode) {
        const signed char* content = attribute;
        attribute += byteSize;
        attributeSize = byteSize;
        return content;
    }
    if (byteSize == eEscapeCode) {
        attribute += sizeof(uint32);
        ReadAttributeSize(start, attributeSize);
        return start;
    }
    attributeSize = ReadValue<uint32>(attribute);
    const signed char* content = attribute;
    attribute += attributeSize;
    return content;
}

// 180028190  code/core/serialization/binarynodeutil.cpp:263
// Looks from where the last search ended (rCacheLoopCount attributes from the end, at rpCacheAttributes), then from the
// start up to there: attributes read in the order they are stored are found at once. Null when there is none.
const signed char* binarynodeutils::GetAttributeData(const CStringID& key, uint32& attributeSize,
                                                     uint32& rCacheLoopCount, const signed char*& rpCacheAttributes,
                                                     const signed char* pAttributes) {
    const signed char* cacheAttributes = rpCacheAttributes;
    uint32 cacheLoopCount = rCacheLoopCount;
    for (; rCacheLoopCount != 0; rCacheLoopCount--) {
        CStringID id(ReadValue<uint32>(rpCacheAttributes));
        if (id == key) {
            const signed char* data = SkipAttributeSizeAndContent(rpCacheAttributes, attributeSize);
            rCacheLoopCount--;
            return data;
        }
        SkipAttributeSizeAndContent(rpCacheAttributes);
    }
    rpCacheAttributes = pAttributes;
    bool escapeCode;
    ReadPackedSize(rpCacheAttributes, rCacheLoopCount, escapeCode);
    for (uint32 i = 0; i < rCacheLoopCount - cacheLoopCount; i++) {
        CStringID id(ReadValue<uint32>(rpCacheAttributes));
        if (id == key) {
            const signed char* data = SkipAttributeSizeAndContent(rpCacheAttributes, attributeSize);
            rCacheLoopCount -= i + 1;
            return data;
        }
        SkipAttributeSizeAndContent(rpCacheAttributes);
    }
    rCacheLoopCount = cacheLoopCount;
    rpCacheAttributes = cacheAttributes;
    return nullptr;
}

// 180028370  source file not known  Makes a node and, after it, its children.
void binarynodeutils::BuildNode(signed char*& nodeBuffer, ndVector<const signed char*>& uniqueNodes,
                                const signed char* const data, const signed char*& buffer, bool debugStrings,
                                uint32 extraChildCount, const ConstructNode& constructNode) {
    uint32 childCount;
    bool escapeCode;
    ReadPackedSize(buffer, childCount, escapeCode);
    const signed char* tag = buffer;
    CStringID id;
    ReadSerializationID(buffer, id, debugStrings);
    uniqueNodes.InlinePushBack(nodeBuffer);
    const signed char* attributes = buffer;
    uint32 attributeCount;
    ReadPackedSize(buffer, attributeCount, escapeCode);
    for (uint32 i = 0; i < attributeCount; i++) {
        buffer += sizeof(uint32);
        SkipAttributeSizeAndContent(buffer);
    }
    // Every node is given the root's extra children, not only the root: see CReadOnlyBinaryNode::LoadFromBuffer.
    Gear::SacPair<const signed char*, long*> node =
        constructNode(nodeBuffer, data, tag, attributes, childCount, extraChildCount);
    for (uint32 i = 0; i < childCount; i++) {
        long& offset = node.second[i];
        const signed char* child = buffer;
        uint32 nodeID;
        ReadPackedSize(child, nodeID, escapeCode);
        if (escapeCode) {
            offset = (long)(uniqueNodes[nodeID] - node.first);
            buffer = child;
        } else {
            offset = (long)(nodeBuffer - node.first);
            BuildNode(nodeBuffer, uniqueNodes, data, buffer, debugStrings, extraChildCount, constructNode);
        }
    }
}
