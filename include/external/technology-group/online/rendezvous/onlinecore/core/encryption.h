// OnlineCore/src/Core/Encryption: Interface/EncryptionAlgorithm.h, RC4/RC4Encryption.h
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/core/buffer.h"

extern "C" __declspec(dllimport) void EnterCriticalSection(void* p);
extern "C" __declspec(dllimport) void LeaveCriticalSection(void* p);

namespace rdv {
class HighResolutionChrono {
public:
    void Reset();
    uint64 GetElapsed(bool bReset);
    uint64 m_uiStart;
    uint64 m_uiTotal;
};

class MutexPrimitive {
public:
    static __forceinline bool IsNoOp() { return s_bNoOp; }

private:
    FC4_EXTERN_MEMBER bool s_bNoOp;  // set when the library runs in one thread
};

class CriticalSection {
public:
    __forceinline void Enter() {
        if (MutexPrimitive::IsNoOp())
            return;
        m_oChrono.Reset();
        if (!MutexPrimitive::IsNoOp())
            EnterCriticalSection(m_pSection);
    }
    __forceinline void Leave() {
        if (MutexPrimitive::IsNoOp())
            return;
        m_oChrono.GetElapsed(false);
        if (!MutexPrimitive::IsNoOp())
            LeaveCriticalSection(m_pSection);
    }

    void* m_pSection;
    char unk_08[0x10];
    HighResolutionChrono m_oChrono;
};
FC4_OFFSET(CriticalSection, m_oChrono, 0x18);

class Key : public RefCountedObject {
public:
    __forceinline unsigned int GetLength() const { return (unsigned int)((int)(uint64)m_pEnd - (int)(uint64)m_pBegin); }
    __forceinline const unsigned char* GetContentPtr() const { return m_pBegin == m_pEnd ? nullptr : m_pBegin; }

    unsigned char* m_pBegin;  // a std::vector
    unsigned char* m_pEnd;
    unsigned char* m_pCapacity;
};
FC4_SIZE(Key, 0x28);

// Overloads are declared in the reverse of their vtable order, as the compiler puts them there.
class EncryptionAlgorithm : public RootObject {
public:
    virtual ~EncryptionAlgorithm();
    virtual unsigned int Encrypt(const Buffer& oIn, Buffer* pOut);
    virtual unsigned int Encrypt(Buffer* pBuffer);
    virtual unsigned int Decrypt(const Buffer& oIn, Buffer* pOut);
    virtual unsigned int Decrypt(Buffer* pBuffer);
    virtual bool GetErrorString(unsigned int uiErrorCode, char* szError, unsigned int uiSize);
    virtual bool SetKey(const Key& oKey);
    virtual bool SetKey(const unsigned char* pKey, unsigned int uiLength);
    virtual void KeyHasChanged();

protected:
    Key m_keyEncryption;
    char unk_30[0x10];
    unsigned int m_uiMinimumKeyLength;
    unsigned int m_uiMaximumKeyLength;
};
FC4_SIZE(EncryptionAlgorithm, 0x48);

// Every packet starts from the key's state again, so equal positions of all packets have the same key stream.
class RC4Encryption : public EncryptionAlgorithm {
public:
    virtual ~RC4Encryption();
    virtual void KeyHasChanged();
    virtual unsigned int Encrypt(const Buffer& oIn, Buffer* pOut);
    virtual unsigned int Encrypt(Buffer* pBuffer);
    virtual unsigned int Decrypt(const Buffer& oIn, Buffer* pOut);
    virtual unsigned int Decrypt(Buffer* pBuffer);

private:
    void EncryptDecrypt(unsigned char* pData, unsigned int uiSize);
    void PrepareEncryption();

    unsigned char m_bState[256];
    unsigned char m_bStateCopy[256];
    unsigned char m_bKeyX;
    unsigned char m_bKeyY;
    CriticalSection* m_pCriticalSection;
};
FC4_SIZE(RC4Encryption, 0x258);
}  // namespace rdv
