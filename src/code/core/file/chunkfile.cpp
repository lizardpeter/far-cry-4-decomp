#include "code/core/file/chunkfile.h"
#include "code/core/basic/byteswap.h"
#include "code/core/mem/memmng.h"

void CChunkWriter::SwapIfNeeded(uint32& value) {
    if (!m_littleEndian)
        value = SwapBytes(value);
}

// 1800052B0  code/core/file/chunkfile.cpp:35
CChunkWriter::CChunkWriter(unsigned int bufferSize, bool littleEndian, unsigned int offsetInOutputFile)
    : m_offsetInFile(offsetInOutputFile), m_littleEndian(littleEndian), m_chunkOffsetStackSize(0) {
    m_data = (unsigned char*)CMemMng::NMalloc(bufferSize, 0);
    m_dataSizeMax = bufferSize;
    m_dataSize = 0;
}

// 18014E050  code/core/file/chunkfile.cpp:42
CChunkWriter::~CChunkWriter() { CMemMng::NFree(m_data); }

// 180006C00  code/core/file/chunkfile.cpp:50  Nothing keeps the nesting within the ten levels there is room for.
void CChunkWriter::OpenChunk(unsigned int type, unsigned int version) {
    if (m_chunkOffsetStackSize)
        GetOpenChunk()->chunkCount++;
    unsigned int offset = GrowData(sizeof(SChunkHeader));
    SChunkHeader* header = (SChunkHeader*)(m_data + offset);
    header->type = type;
    header->version = version;
    header->size = sizeof(SChunkHeader);
    header->contentSize = 0;
    header->chunkCount = 0;
    m_chunkOffsetStack[m_chunkOffsetStackSize] = offset;
    m_chunkOffsetStackSize++;
}

// 180006CC0  code/core/file/chunkfile.cpp:77
void CChunkWriter::AddChunkData(const void* data, unsigned int size) {
    unsigned int offset = GrowData(size);
    memcpy(m_data + offset, data, size);
    if (m_chunkOffsetStackSize) {
        SChunkHeader* header = GetOpenChunk();
        header->size += size;
        header->contentSize += size;
    }
}

// 180008200  code/core/file/chunkfile.cpp:129
void CChunkWriter::CloseChunk() {
    SChunkHeader* header = GetOpenChunk();
    m_chunkOffsetStackSize--;
    if (m_chunkOffsetStackSize)
        GetOpenChunk()->size += header->size;
    SwapIfNeeded(header->type);
    SwapIfNeeded(header->version);
    SwapIfNeeded(header->size);
    SwapIfNeeded(header->contentSize);
    SwapIfNeeded(header->chunkCount);
}

// 180005300  code/core/file/chunkfile.cpp:169  Returns where the new bytes start. A buffer of size 0 never grows enough.
unsigned int CChunkWriter::GrowData(unsigned int size) {
    unsigned int wanted = m_dataSize + size;
    if (m_dataSizeMax < wanted) {
        unsigned int step = m_dataSizeMax;
        do {
            m_dataSizeMax += step;
        } while (m_dataSizeMax < wanted);
        unsigned char* data = (unsigned char*)CMemMng::NMalloc(m_dataSizeMax, 0);
        memcpy(data, m_data, m_dataSize);
        CMemMng::NFree(m_data);
        m_data = data;
    }
    unsigned int offset = m_dataSize;
    m_dataSize += size;
    return offset;
}

// 180005380  code/core/file/chunkfile.cpp:199
CChunkReader_B2L::CChunkReader_B2L(const void* data) {
    m_chunkHeader = *(const SChunkHeader*)data;
    m_chunkHeader.type = SwapBytes(m_chunkHeader.type);
    m_chunkHeader.version = SwapBytes(m_chunkHeader.version);
    m_chunkHeader.size = SwapBytes(m_chunkHeader.size);
    m_chunkHeader.contentSize = SwapBytes(m_chunkHeader.contentSize);
    m_chunkHeader.chunkCount = SwapBytes(m_chunkHeader.chunkCount);
    m_data = (const unsigned char*)data + sizeof(SChunkHeader);
    m_contentData = (const unsigned char*)data + ((uint64)m_chunkHeader.size - m_chunkHeader.contentSize);
}
