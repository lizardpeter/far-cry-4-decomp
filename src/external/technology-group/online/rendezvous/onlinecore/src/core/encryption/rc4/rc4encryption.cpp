// OnlineCore/src/Core/Encryption/RC4/RC4Encryption.cpp
#include "external/technology-group/online/rendezvous/onlinecore/core/encryption.h"

namespace rdv {
static __forceinline void SwapByte(unsigned char* pA, unsigned char* pB) {
    unsigned char by = *pA;
    *pA = *pB;
    *pB = by;
}

// 1820B2350  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:46
void RC4Encryption::KeyHasChanged() {
    PrepareEncryption();
}

// 1820BE5A0  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:70
void RC4Encryption::EncryptDecrypt(unsigned char* pData, unsigned int uiSize) {
    m_pCriticalSection->Enter();
    if (m_keyEncryption.GetLength() != 0) {
        m_bKeyX = 0;
        m_bKeyY = 0;
        memcpy(m_bStateCopy, m_bState, sizeof(m_bStateCopy));
        unsigned char x = m_bKeyX, y = m_bKeyY;
        for (unsigned int i = 0; i < uiSize; ++i) {
            x = (x + 1) % 256;
            y = (m_bStateCopy[x] + y) % 256;
            SwapByte(&m_bStateCopy[x], &m_bStateCopy[y]);
            pData[i] ^= m_bStateCopy[(m_bStateCopy[x] + m_bStateCopy[y]) % 256];
        }
        m_bKeyX = x;
        m_bKeyY = y;
    }
    m_pCriticalSection->Leave();
}

// 1820B0E20  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:119
void RC4Encryption::PrepareEncryption() {
    for (unsigned int i = 0; i < 256; ++i)
        m_bState[i] = (unsigned char)i;
    m_bKeyX = 0;
    m_bKeyY = 0;
    unsigned char uiKey = 0, uiState = 0;
    for (unsigned int i = 0; i < 256; ++i) {
        uiState = (m_keyEncryption.GetContentPtr()[uiKey] + m_bState[i] + uiState) % 256;
        SwapByte(&m_bState[i], &m_bState[uiState]);
        uiKey = (unsigned char)((uiKey + 1u) % m_keyEncryption.GetLength());
    }
}

// 1820C12B0  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:142
unsigned int RC4Encryption::Encrypt(Buffer* pBuffer) {
    EncryptDecrypt(pBuffer->GetContentPtr(), pBuffer->GetContentSize());
    return 0;
}

// 1820C7500  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:149
unsigned int RC4Encryption::Encrypt(const Buffer& oIn, Buffer* pOut) {
    *pOut = oIn;
    Encrypt(pOut);
    return 0;
}

// 1820C12B0  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:157
unsigned int RC4Encryption::Decrypt(Buffer* pBuffer) {
    EncryptDecrypt(pBuffer->GetContentPtr(), pBuffer->GetContentSize());
    return 0;
}

// 1820C7540  external/technology-group/online/rendezvous/onlinecore/src/core/encryption/rc4/rc4encryption.cpp:165
unsigned int RC4Encryption::Decrypt(const Buffer& oIn, Buffer* pOut) {
    *pOut = oIn;
    Decrypt(pOut);
    return 0;
}
}  // namespace rdv
