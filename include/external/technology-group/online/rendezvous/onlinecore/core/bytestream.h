// OnlineCore/src/Core/ByteStream.h
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/core/buffer.h"

namespace rdv {
class SystemError {
public:
    static void SignalError(const char* szFile, unsigned int uiLine, unsigned int uiErrorCode, unsigned int uiExtra);
};

// Values one after the other in a Buffer, little endian. Reading past the end sets the error flag and reads what is left.
class ByteStream : public RootObject {
public:
    virtual ~ByteStream();
    virtual bool ValidateBufferLimit(unsigned int uiSize);

    bool AppendRaw(const unsigned char* pData, unsigned int uiSize);
    bool ExtractRaw(unsigned char* pData, unsigned int uiSize);
    bool Append(const unsigned char* pData, unsigned int uiTypeSize, unsigned int uiNbElements);
    bool Extract(unsigned char* pData, unsigned int uiTypeSize, unsigned int uiNbElements);
    bool AppendString(const char* szString, unsigned int uiMaxSize);
    bool AppendString(const char* szString, unsigned int uiMaxSize, uint64 uiLength);
    bool ExtractString(char* szString, unsigned short uiMaxSize);
    bool SetPosition(unsigned int uiPosition);
    ByteStream& operator<<(const bool& bValue);
    ByteStream& operator>>(bool& bValue);

    bool m_bErrorHasOccured;
    Buffer* m_pBuffer;
    unsigned int m_uiPosition;
    volatile int m_uiValidateBufferErrorCount;
};
FC4_OFFSET(ByteStream, m_bErrorHasOccured, 0x8);
FC4_OFFSET(ByteStream, m_pBuffer, 0x10);
FC4_OFFSET(ByteStream, m_uiPosition, 0x18);
FC4_SIZE(ByteStream, 0x20);
}  // namespace rdv
