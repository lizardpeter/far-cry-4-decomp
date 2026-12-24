#include "fc4_emit.h"
#undef FC4_EMIT
#define FC4_EMIT  // the headers' functions stay the game's own
#include "code/core/serialization/readonlybinarynode.h"
#include "code/core/file/file.h"
#include "runtime/enhanced.h"

namespace {
constexpr uint32 MAGIC = 0x4643626E, HEADER_SIZE = 16, MAX_DEPTH = 256;

// Goes over a stored tree as binarynodeutils::BuildNode does, but never past its end.
class CheckedTree {
public:
    CheckedTree(const signed char* data, uint32 size) : m_begin(data), m_at(data), m_end(data + size) {}

    // The bytes the tree takes, or 0 if it isn't one that the game can read.
    uint32 Check() {
        uint32 magic, versionAndFlags;
        if (!Read(magic) || !Read(versionAndFlags) || !Read(m_nodeCount) || !Read(m_linkCount))
            return 0;
        if (magic != MAGIC || (versionAndFlags & 0xFFFF) != 2 || m_nodeCount == 0)
            return 0;
        if (!Has(m_nodeCount) || !Has(m_linkCount))  // each takes more than a byte, and room for them is made at once
            return 0;
        m_debugStrings = (versionAndFlags & 0x10000) != 0;
        return Node(0) ? (uint32)(m_at - m_begin) : 0;
    }
    uint64 GetIndexSize() const { return ((uint64)m_nodeCount * 5 + m_linkCount) * 8; }

private:
    bool Has(uint64 size) const { return (uint64)(m_end - m_at) >= size; }
    template <class T> bool Read(T& value) {
        if (!Has(sizeof(T)))
            return false;
        value = *(const T*)m_at;
        m_at += sizeof(T);
        return true;
    }
    bool Skip(uint64 size) {
        if (!Has(size))
            return false;
        m_at += size;
        return true;
    }
    // `escape`: 0 for a plain size, else its first byte: 0xFE for a reference, 0xFF for a long size.
    bool ReadPacked(uint32& size, unsigned char& escape) {
        unsigned char first;
        if (!Read(first))
            return false;
        escape = first < 0xFE ? 0 : first;
        size = first;
        return !escape || Read(size);
    }
    bool Attribute() {
        uint32 size;
        unsigned char escape;
        const signed char* start = m_at + sizeof(uint32);
        if (!Skip(sizeof(uint32)) || !ReadPacked(size, escape))
            return false;
        if (escape != 0xFE)
            return Skip(size);
        // The content is an earlier attribute's, `size` bytes before this one.
        if (size > (uint64)(start - m_begin) - HEADER_SIZE)
            return false;
        CheckedTree earlier(start - size, (uint32)(m_end - (start - size)));
        return earlier.ReadPacked(size, escape) && escape != 0xFE && earlier.Has(size);
    }
    bool Node(uint32 depth) {
        uint32 childCount, attributeCount, length;
        unsigned char escape;
        if (depth == MAX_DEPTH || m_nodes == m_nodeCount || !ReadPacked(childCount, escape) || !Skip(sizeof(uint32)))
            return false;
        if (m_debugStrings && (!Read(length) || !Skip(length)))
            return false;
        m_nodes++;
        if (childCount > m_linkCount - m_links || !ReadPacked(attributeCount, escape))
            return false;
        m_links += childCount;
        for (uint32 i = 0; i < attributeCount; i++) {
            if (!Attribute())
                return false;
        }
        for (uint32 i = 0; i < childCount; i++) {
            const signed char* child = m_at;
            uint32 number;
            if (!ReadPacked(number, escape))
                return false;
            if (escape == 0xFE) {
                if (number >= m_nodes)
                    return false;
            } else {
                m_at = child;
                if (!Node(depth + 1))
                    return false;
            }
        }
        return true;
    }

    const signed char* m_begin;
    const signed char* m_at;
    const signed char* m_end;
    uint32 m_nodeCount = 0, m_linkCount = 0;  // what the header says there is room for
    uint32 m_nodes = 0, m_links = 0;          // what there was so far
    bool m_debugStrings = false;
};

__forceinline uint64 Align8(uint64 size) { return (size + 7) & ~7ull; }
}  // namespace

// P0114 (B0097, B0099). 1800313F0
// The original writes the places of the later roots over the nodes behind the first one, and tells every node that it has
// that many children more. It also keeps them as 32-bit distances between blocks of the heap, which can be further apart.
// Here the first root has room for them, and all trees are in one block. A file that is cut off or damaged isn't loaded.
bool CReadOnlyBinaryNode::LoadFromFile(IFile* file) {
    if (!file)
        return false;
    uint32 fileSize = (uint32)file->GetSize();
    signed char* buffer = (signed char*)CMemMng::NMalloc(fileSize, 0);
    m_dataBuffer = buffer;
    m_dataSize = fileSize;
    if (file->Read(buffer, fileSize) != fileSize)
        return false;

    uint32 rootCount = 0, firstSize = 0;
    uint64 indexSize = 0;
    for (uint32 position = 0; position < fileSize || !rootCount; rootCount++) {
        CheckedTree tree(buffer + position, fileSize - position);
        uint32 size = tree.Check();
        if (size == 0) {
            EnhancedLog("files: a binary node file is damaged and isn't loaded");
            return false;
        }
        if (!rootCount)
            firstSize = size;
        position += size;
        indexSize += tree.GetIndexSize();
    }
    if (rootCount == 1)
        return LoadFromBuffer(buffer, fileSize, true, nullptr) != 0;

    uint32 extra = rootCount - 1;
    indexSize += Align8(extra * sizeof(long));
    if (indexSize > 0x7FFFFFFF)
        return false;
    signed char* index = (signed char*)CMemMng::NMalloc((uint32)indexSize, 0);
    signed char* to = index;
    uint32 position = 0;
    for (uint32 i = 0; i < rootCount; i++) {
        CheckedTree tree(buffer + position, fileSize - position);
        uint32 size = tree.Check(), treeIndexSize = (uint32)tree.GetIndexSize();
        LoadFromBuffer(buffer + position, size, false, nullptr);
        CReadOnlyBinaryNode_Fake* from = m_fakeNode;
        if (i == 0) {
            // The nodes behind the root move, as one, to make room.
            uint32 childCount = from->m_numChildren;
            uint64 oldRootSize = Align8(sizeof(*from) + childCount * sizeof(long));
            uint64 newRootSize = Align8(sizeof(*from) + (childCount + extra) * sizeof(long));
            memcpy(to, (void*)from, sizeof(*from) + childCount * sizeof(long));
            CReadOnlyBinaryNode_Fake* root = (CReadOnlyBinaryNode_Fake*)to;
            root->m_numChildren = childCount + extra;
            for (uint32 child = 0; child < childCount; child++)
                root->GetChildrenOffsets()[child] += (long)(newRootSize - oldRootSize);
            memcpy(to + newRootSize, (signed char*)from + oldRootSize, treeIndexSize - oldRootSize);
            to += treeIndexSize + (newRootSize - oldRootSize);
        } else {
            memcpy(to, (void*)from, treeIndexSize);  // distances inside a tree stay what they are
            CReadOnlyBinaryNode_Fake* root = (CReadOnlyBinaryNode_Fake*)index;
            root->GetChildrenOffsets()[root->m_numChildren - extra + i - 1] = (long)(to - index);
            to += treeIndexSize;
        }
        CMemMng::NFree(from);
        position += size;
    }
    m_fakeNode = (CReadOnlyBinaryNode_Fake*)index;
    m_dataSize = firstSize;  // what a clone or a saved copy has, as in the original
    return true;
}
