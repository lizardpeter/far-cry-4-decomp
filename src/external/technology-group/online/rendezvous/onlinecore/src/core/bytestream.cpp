// OnlineCore/src/Core/ByteStream.cpp
#include "external/technology-group/online/rendezvous/onlinecore/core/bytestream.h"

namespace rdv {
// 1820C6C90  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:75
bool ByteStream::AppendRaw(const unsigned char* pData, unsigned int uiSize) {
    return m_pBuffer->AppendData(pData, uiSize, Buffer::c_uiAtEnd);
}

// 1820C0FD0  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:80
bool ByteStream::ExtractRaw(unsigned char* pData, unsigned int uiSize) {
    bool bAll = true;
    if (!ValidateBufferLimit(uiSize)) {
        uiSize = m_pBuffer->GetContentSize() - m_uiPosition;
        bAll = false;
    }
    if (uiSize != 0) {
        if (m_uiPosition + uiSize > m_pBuffer->m_uiContentSize)
            SystemError::SignalError(nullptr, 0, 0xE0000019, 0);
        else
            memcpy(pData, m_pBuffer->m_pData + m_uiPosition, uiSize);
        m_uiPosition += uiSize;
    }
    return bAll;
}

// 1820AAAE0  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:98
bool ByteStream::ValidateBufferLimit(unsigned int uiSize) {
    if (m_pBuffer->m_uiContentSize - m_uiPosition < uiSize) {
        __atomic_add_fetch(&m_uiValidateBufferErrorCount, 1, __ATOMIC_SEQ_CST);
        m_bErrorHasOccured = true;
        return false;
    }
    return true;
}

// 1820C6D20  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:154
bool ByteStream::Append(const unsigned char* pData, unsigned int uiTypeSize, unsigned int uiNbElements) {
    return AppendRaw(pData, uiTypeSize * uiNbElements);
}

// 1820C1070  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:197
bool ByteStream::Extract(unsigned char* pData, unsigned int uiTypeSize, unsigned int uiNbElements) {
    return ExtractRaw(pData, uiTypeSize * uiNbElements);
}

// 1820CEF20  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:269
bool ByteStream::AppendString(const char* szString, unsigned int uiMaxSize) {
    return AppendString(szString, uiMaxSize, strlen(szString));
}

// 1820C9870  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:276
// A string is its size with the final zero, in 16 bits, and its characters with the final zero.
bool ByteStream::AppendString(const char* szString, unsigned int uiMaxSize, uint64 uiLength) {
    if (!szString)
        return true;
    if (uiMaxSize > 0x10000)
        uiMaxSize = 0x10000;
    if (uiLength > uiMaxSize - 1) {
        m_bErrorHasOccured = true;
        return false;
    }
    unsigned short uiSize = (unsigned short)(uiLength + 1);
    m_pBuffer->AppendData(&uiSize, sizeof(uiSize), Buffer::c_uiAtEnd);
    AppendRaw((const unsigned char*)szString, (unsigned int)uiLength + 1);
    return true;
}

// 1820C3E30  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:307
bool ByteStream::ExtractString(char* szString, unsigned short uiMaxSize) {
    unsigned short uiSize;
    if (!ExtractRaw((unsigned char*)&uiSize, sizeof(uiSize)) || uiSize == 0)
        return false;
    if (uiSize > uiMaxSize) {
        unsigned int* pBlock = (unsigned int*)EalMemAlloc(uiSize + 4, 4, 0, c_iMemoryTag);  // its size, then the array
        *pBlock = uiSize;
        char* szWhole = (char*)(pBlock + 1);
        ExtractRaw((unsigned char*)szWhole, uiSize);
        memcpy(szString, szWhole, uiMaxSize);
        szString[uiMaxSize - 1] = 0;
        CMemMngPrivate::DoFree(pBlock);
        m_bErrorHasOccured = true;
        return false;
    }
    return ExtractRaw((unsigned char*)szString, uiSize);
}

// 1820AD4B0  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:345
bool ByteStream::SetPosition(unsigned int uiPosition) {
    if (uiPosition > m_pBuffer->GetContentSize())
        return false;
    m_uiPosition = uiPosition;
    return true;
}

// 1820C9940  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:410
ByteStream& ByteStream::operator<<(const bool& bValue) {
    unsigned char byValue = bValue ? 1 : 0;
    m_pBuffer->AppendData(&byValue, 1, Buffer::c_uiAtEnd);
    return *this;
}

// 1820C3F60  external/technology-group/online/rendezvous/onlinecore/src/core/bytestream.cpp:416
ByteStream& ByteStream::operator>>(bool& bValue) {
    unsigned char byValue;  // unset if there is nothing left, as in the original
    ExtractRaw(&byValue, 1);
    bValue = byValue != 0;
    return *this;
}
}  // namespace rdv
