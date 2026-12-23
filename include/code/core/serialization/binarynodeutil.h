// Sizes and names as the binary node formats store them. docs/serialization.md describes the formats.
#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/core/containers/vector.h"
#include "code/core/file/file.h"
#include "code/core/serialization/serializationid.h"
#include "external/gear/container/rbtree.h"

// A packed size's first byte: a size below eEscapeCode, or what the four bytes after it are.
enum EPackedSize {     // our names
    eEscapeCode = 0xFE,  // a reference: to a node by number, or to an attribute's content by distance
    eLongSize = 0xFF,    // a size
};

class CBinaryNodeUtils {
public:
    static bool WriteEscapeCode(IFile* file, uint32 escapeValue);
    static bool WritePackedSize(IFile* file, uint32 size);
    static __forceinline bool ReadPackedSize(IFile* file, uint32& size, bool& escapeCode) {
        unsigned char byteSize;
        bool success = file->Read(&byteSize, sizeof(byteSize)) == sizeof(byteSize);
        if (byteSize < eEscapeCode)
            size = byteSize;
        else
            success &= file->Read(&size, sizeof(size)) == sizeof(size);
        escapeCode = byteSize == eEscapeCode;
        return success;
    }
    static __forceinline bool WriteStringID(IFile* file, const CStringID& id, bool) {
        uint32 value = id.GetUniqueID();
        return file->Write(&value, sizeof(value)) == sizeof(value);
    }
    static bool ReadSerializationID(IFile* file, CSerializationID& serializationID, bool debugStrings);
};

// The same for a node tree read in place from memory.
namespace binarynodeutils {
template <class T> __forceinline T ReadValue(const signed char*& buffer) {  // our name
    T value = *(const T*)buffer;
    buffer += sizeof(T);
    return value;
}
void ReadSerializationID(const signed char*& buffer, CStringID& serializationID, bool debugStrings);
const signed char* SkipAttributeSizeAndContent(const signed char*& attribute, uint32& attributeSize);
const signed char* GetAttributeData(const CStringID& key, uint32& attributeSize, uint32& rCacheLoopCount,
                                    const signed char*& rpCacheAttributes, const signed char* pAttributes);

__forceinline void ReadPackedSize(const signed char*& buffer, uint32& size, bool& escapeCode) {
    unsigned char byteSize = ReadValue<unsigned char>(buffer);
    if (byteSize < eEscapeCode)
        size = byteSize;
    else
        size = ReadValue<uint32>(buffer);
    escapeCode = byteSize == eEscapeCode;
}
// Reads an attribute's size and leaves `attribute` at its content, which may be an earlier attribute's.
__forceinline void ReadAttributeSize(const signed char*& attribute, uint32& attributeSize) {
    const signed char* start = attribute;
    bool escapeCode;
    ReadPackedSize(attribute, attributeSize, escapeCode);
    if (escapeCode) {
        attribute = start - attributeSize;
        ReadPackedSize(attribute, attributeSize, escapeCode);
    }
}
__forceinline void SkipAttributeSizeAndContent(const signed char*& attribute) {
    unsigned char byteSize = ReadValue<unsigned char>(attribute);
    if (byteSize < eEscapeCode)
        attribute += byteSize;
    else if (byteSize == eEscapeCode)
        attribute += sizeof(uint32);
    else
        attribute += sizeof(uint32) + *(const uint32*)attribute;
}

// Makes the memory of all the nodes at once: (unique nodes, links to children, extra children of the root) -> the
// memory and its size.
typedef CSimpleCallback3<Gear::SacPair<signed char*, uint32>, const uint32, const uint32, const uint32> AllocateNodes;
// Makes one node in it: (the free part of the memory, the whole data, the node's tag, its attributes, its children,
// the extra ones) -> the node and where the distances to its children go.
typedef CSimpleCallback6<Gear::SacPair<const signed char*, long*>, signed char*&, const signed char* const,
                         const signed char*, const signed char*, const uint32, const uint32>
    ConstructNode;

void BuildNode(signed char*& nodeBuffer, ndVector<const signed char*>& uniqueNodes, const signed char* const data,
               const signed char*& buffer, bool debugStrings, uint32 extraChildCount,
               const ConstructNode& constructNode);

struct SNodeCreationInfo {
    const signed char* pFirstNode;
    uint32 bytesWritten;  // read, in fact
    uint32 uniqueNodeCount;
    uint32 childLinkCount;
};
__forceinline SNodeCreationInfo LoadFromBuffer(const signed char* const data, const signed char*& buffer,
                                               uint32 extraChildCount, const AllocateNodes& allocateNodes,
                                               const ConstructNode& constructNode) {
    SNodeCreationInfo info = {nullptr, 0, 0, 0};
    if (ReadValue<uint32>(buffer) != 0x4643626E)
        return info;
    if (ReadValue<unsigned short>(buffer) != 2)
        return info;
    bool debugStrings = (ReadValue<unsigned short>(buffer) & 1) != 0;
    uint32 uniqueNodeCount = ReadValue<uint32>(buffer);
    uint32 childLinkCount = ReadValue<uint32>(buffer);
    if (uniqueNodeCount == 0 && childLinkCount == 0)
        return info;
    signed char* nodeBuffer = allocateNodes(uniqueNodeCount, childLinkCount, extraChildCount).first;
    info.pFirstNode = nodeBuffer;
    ndVector<const signed char*> uniqueNodes;
    if (uniqueNodeCount != 0)
        ndVector<const signed char*>::CodeNative(uniqueNodes).ResizeBuffer(0, uniqueNodeCount, 8);
    BuildNode(nodeBuffer, uniqueNodes, data, buffer, debugStrings, extraChildCount, constructNode);
    info.bytesWritten = (uint32)(buffer - data);
    info.uniqueNodeCount = uniqueNodeCount;
    info.childLinkCount = childLinkCount;
    return info;
}
}  // namespace binarynodeutils
