// Files made of nested chunks (materials, textures' containers, ...).
#pragma once
#include "fc4.h"

struct SChunkHeader {
    uint32 type;
    uint32 version;
    uint32 size;         // header, content and child chunks
    uint32 contentSize;  // the content alone, which comes after the child chunks
    uint32 chunkCount;
};
FC4_SIZE(SChunkHeader, 0x14);

// Builds a chunk file in memory.
class CChunkWriter {
public:
    CChunkWriter(unsigned int bufferSize, bool littleEndian, unsigned int offsetInOutputFile);
    ~CChunkWriter();
    void OpenChunk(unsigned int type, unsigned int version);  // inside the one that is open
    void AddChunkData(const void* data, unsigned int size);
    void CloseChunk();

private:
    unsigned int GrowData(unsigned int size);
    __forceinline SChunkHeader* GetOpenChunk() {  // our name
        return (SChunkHeader*)(m_data + m_chunkOffsetStack[m_chunkOffsetStackSize - 1]);
    }
    __forceinline void SwapIfNeeded(uint32& value);  // our name

public:
    const unsigned int m_offsetInFile;

private:
    bool m_littleEndian;
    unsigned char* m_data;
    unsigned int m_dataSize;
    unsigned int m_dataSizeMax;
    unsigned int m_chunkOffsetStack[10];
    unsigned int m_chunkOffsetStackSize;
};
FC4_SIZE(CChunkWriter, 0x48);

// One chunk of a big-endian file, on a little-endian machine.
class CChunkReader_B2L {
public:
    CChunkReader_B2L(const void* data);
    __forceinline const SChunkHeader& GetChunkHeader() const { return m_chunkHeader; }
    __forceinline const void* GetChunkContent() const { return m_contentData; }

private:
    const unsigned char* m_data;         // what follows the header
    const unsigned char* m_contentData;
    SChunkHeader m_chunkHeader;
};
FC4_SIZE(CChunkReader_B2L, 0x28);
