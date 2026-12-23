// CDataBlob: a block of memory with its size, owned or not.
#pragma once
#include "code/core/mem/memmng.h"

class CDataBlob {
public:
    __forceinline CDataBlob() : m_data(nullptr), m_size(0), m_ownsData(false) {}
    __forceinline ~CDataBlob() { Free(); }

    __forceinline void Free() {
        if (m_ownsData) {
            CMemMng::NFree(m_data);
            m_data = nullptr;
            m_size = 0;
            m_ownsData = false;
        }
    }
    __forceinline void AllocateAligned(uint32 size, bool ownsData, uint32 align) {
        void* data = CMemMng::NMalloc(size, align);
        m_size = size;
        m_ownsData = ownsData;
        m_data = data;
    }
    __forceinline void Assign(void* data, uint32 size) {
        m_data = data;
        m_size = size;
    }
    __forceinline void AssumeOwnership(bool ownsData) { m_ownsData = ownsData; }

    void* m_data;
    uint32 m_size;
    bool m_ownsData;
};
FC4_SIZE(CDataBlob, 0x10);
