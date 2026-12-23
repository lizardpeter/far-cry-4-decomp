// CRenderStats, partial: the counters the device layer increments, from any thread.
#pragma once
#include "fc4.h"

class CRenderStats {
public:
    unsigned char unk_0[0xa0];
    volatile long m_resolveCount;  // our names, all of them
    volatile long m_colorClearCount;
    volatile long m_depthClearCount;
    volatile long m_vertexBufferCreateCount;
    volatile long m_indexBufferCreateCount;
    volatile long m_textureCreateCount;
    volatile long m_vertexDeclarationCreateCount;
    volatile long m_vertexBufferLockCount;
    volatile long m_indexBufferLockCount;
    volatile long unk_c4;
    volatile long m_textureLockCount;

    __forceinline static CRenderStats* GetInstance() { return ms_instance; }
    __forceinline static void Increment(volatile long& count) { __atomic_add_fetch(&count, 1, __ATOMIC_SEQ_CST); }

private:
    FC4_EXTERN_MEMBER CRenderStats* ms_instance;
};
FC4_OFFSET(CRenderStats, m_indexBufferLockCount, 0xc0);
