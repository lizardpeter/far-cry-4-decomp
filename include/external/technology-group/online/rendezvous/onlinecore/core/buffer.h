// OnlineCore/src/Core/Buffer.h
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/core/fixedsizememorypool.h"

namespace rdv {
class RootObject {};

class RefCountedObject : public RootObject {
public:
    __forceinline RefCountedObject() : m_refCount(1) {}
    __forceinline RefCountedObject(const RefCountedObject& other) : m_refCount(other.m_refCount) {}
    __forceinline virtual ~RefCountedObject() { m_refCount = 0; }
    static __forceinline void operator delete(void* p) { CMemMngPrivate::DoFree(p); }
    virtual RefCountedObject* AcquireRef();
    virtual void ReleaseRef();

protected:
    volatile int m_refCount;
};
FC4_SIZE(RefCountedObject, 0x10);

// Buffer objects have a pool of their own, separate from their 1024-byte data blocks.
using BufferPool = FixedSizeMemoryPool<32, 32>;
FC4_EXTERN_STATIC(BufferPool*, _Buffer_Pool);

// Bytes that grow. `m_uiContentSize` of the `m_uiBufSize` are in use.
class Buffer : public RefCountedObject {
public:
    explicit Buffer(unsigned int uiSize);
    Buffer(const Buffer& other);
    virtual ~Buffer();
    static __forceinline void* operator new(uint64) noexcept { return _Buffer_Pool->Allocate(); }
    static __forceinline void operator delete(void* p) { _Buffer_Pool->Free(p); }

    static const unsigned int c_uiAtEnd = 0xFFFFFFFF;
    bool AppendData(const void* pData, unsigned int uiSize, unsigned int uiOffset);
    void Clear();
    Buffer& operator=(const Buffer& other);
    Buffer& operator+=(const Buffer& other);
    unsigned char* GetContentPtr() const;
    unsigned int GetContentSize() const;
    unsigned int GetSize() const;
    void Resize(unsigned int uiSize);
    unsigned int ComputeCheckSum(unsigned int uiSize, unsigned int uiOffset);
    bool IsCheckSumValid(unsigned int uiCheckSum, unsigned int uiOffset);

    __forceinline void SetContentSize(unsigned int uiSize) {
        if (uiSize <= m_uiBufSize)
            m_uiContentSize = uiSize;
    }

    unsigned char* m_pData;
    mutable unsigned int m_uiContentSize;
    unsigned int m_uiBufSize;

private:
    static __forceinline unsigned char* AllocateDataBuffer(unsigned int uiSize);
    static __forceinline void FreeDataBuffer(unsigned char* pData, unsigned int uiSize);

protected:
    FC4_EXTERN_MEMBER FixedSizeMemoryPool<1024, 32>* s_pDataBufferPool;
};
FC4_OFFSET(Buffer, m_pData, 0x10);
FC4_OFFSET(Buffer, m_uiContentSize, 0x18);
FC4_SIZE(Buffer, 0x20);
}  // namespace rdv
