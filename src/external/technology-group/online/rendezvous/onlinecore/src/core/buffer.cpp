// OnlineCore/src/Core/Buffer.cpp
#include "external/technology-group/online/rendezvous/onlinecore/core/buffer.h"

namespace rdv {
unsigned char* Buffer::AllocateDataBuffer(unsigned int uiSize) {
    if (uiSize == 0)
        return nullptr;
    if (uiSize <= 1024)
        return (unsigned char*)s_pDataBufferPool->Allocate();
    return (unsigned char*)EalMemAlloc(uiSize, 4, 0, c_iMemoryTag);
}

void Buffer::FreeDataBuffer(unsigned char* pData, unsigned int uiSize) {
    if (!pData)
        return;
    if (uiSize <= 1024)
        s_pDataBufferPool->Free(pData);
    else
        CMemMngPrivate::DoFree(pData);
}

// 1820C3B80  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:27
Buffer::Buffer(unsigned int uiSize) {
    m_uiBufSize = uiSize;
    m_uiContentSize = 0;
    m_pData = AllocateDataBuffer(uiSize);
}

// 1820C97E0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:35
Buffer::Buffer(const Buffer& other) : RefCountedObject(other) {
    m_uiBufSize = other.m_uiBufSize;
    m_pData = AllocateDataBuffer(m_uiBufSize);
    m_uiContentSize = other.m_uiContentSize;
    *this = other;
}

// 1820C3C00  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:58
Buffer::~Buffer() {
    FreeDataBuffer(m_pData, m_uiBufSize);
}

// 1820C6AA0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:64
bool Buffer::AppendData(const void* pData, unsigned int uiSize, unsigned int uiOffset) {
    if (uiSize == 0)
        return true;
    unsigned int uiContentSize = m_uiContentSize;
    if (uiOffset == c_uiAtEnd)
        uiOffset = uiContentSize;
    unsigned int uiEnd = uiOffset + uiSize;
    if (uiOffset > uiContentSize || uiEnd > uiContentSize)
        uiContentSize = uiEnd;
    unsigned int uiBufSize = m_uiBufSize ? m_uiBufSize : 1;
    while (uiBufSize < uiContentSize)
        uiBufSize *= 2;
    Resize(uiBufSize);
    memcpy(m_pData + uiOffset, pData, uiSize);
    m_uiContentSize = uiContentSize;
    return true;
}

// 1820AA990  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:114
void Buffer::Clear() {
    m_uiContentSize = 0;
}

// 1820C6B40  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:141
Buffer& Buffer::operator=(const Buffer& other) {
    if (this == &other)
        return *this;
    unsigned int uiSize = other.m_uiContentSize;
    m_uiContentSize = 0;
    if (other.m_uiContentSize > m_uiBufSize)
        Resize(other.m_uiContentSize);
    AppendData(other.m_pData, uiSize, c_uiAtEnd);
    return *this;
}

// 1820C6C00  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:155
Buffer& Buffer::operator+=(const Buffer& other) {
    AppendData(other.m_pData, other.m_uiContentSize, c_uiAtEnd);
    return *this;
}

// 18232D0D0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:178
unsigned char* Buffer::GetContentPtr() const {
    return m_pData;
}

// 1820AA9A0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:183
unsigned int Buffer::GetContentSize() const {
    if (m_uiContentSize > m_uiBufSize)
        m_uiContentSize = m_uiBufSize;
    return m_uiContentSize;
}

// 1820AA9B0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:203
unsigned int Buffer::GetSize() const {
    return m_uiBufSize;
}

// 1820C3C60  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:209
void Buffer::Resize(unsigned int uiSize) {
    if (uiSize == m_uiBufSize)
        return;
    unsigned char* pData = nullptr;
    if (uiSize != 0) {
        pData = AllocateDataBuffer(uiSize);
        if (m_pData)
            memcpy(pData, m_pData, uiSize > m_uiBufSize ? m_uiBufSize : uiSize);
    }
    FreeDataBuffer(m_pData, m_uiBufSize);
    m_pData = pData;
    m_uiBufSize = uiSize;
    m_uiContentSize = uiSize < m_uiContentSize ? uiSize : m_uiContentSize;
}

// 1820AA9C0  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:246
// The sum of the 32-bit words, the last padded with zeros, on top of `uiOffset`.
unsigned int Buffer::ComputeCheckSum(unsigned int uiSize, unsigned int uiOffset) {
    const unsigned int* pWord = (const unsigned int*)m_pData;
    unsigned int uiCheckSum = uiOffset;
    for (unsigned int i = 0; i < uiSize / 4; ++i)
        uiCheckSum += *pWord++;
    unsigned int uiLast = 0;
    for (unsigned int i = 0; i < uiSize % 4; ++i)
        ((unsigned char*)&uiLast)[i] = ((const unsigned char*)pWord)[i];
    return uiCheckSum + uiLast;
}

// 1820AAA90  external/technology-group/online/rendezvous/onlinecore/src/core/buffer.cpp:339
bool Buffer::IsCheckSumValid(unsigned int uiCheckSum, unsigned int uiOffset) {
    if (GetContentSize() < 4)
        return false;
    return ComputeCheckSum(GetContentSize() - 4, uiOffset) == uiCheckSum;
}
}  // namespace rdv
