// CShaderFamily: one .fx file's shaders and what the bits of their IDs mean (partial). docs/shaders.md.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/strings/stringid.h"
#include "external/gear/container/rbtree.h"

__forceinline bool operator<(const CStringID& a, const CStringID& b) { return a.m_value < b.m_value; }

class CShaderOption {
public:
    ndStringBase<char> m_name;
    unsigned int m_bitShift;
    int m_maxValue;
};

class CShaderFamily {
public:
    ndStringBase<char> m_nameString;
    unsigned int m_nameCRC32Lower;
    ndStringBase<char> m_shaderPath;
    uint64 m_validBitMaskForEachBit[64];
    ndMap<CStringID, CShaderOption> m_shaderOptionBitMasks;
    unsigned int m_usedBits;
    uint64 m_touchedBits;
    uint64 m_validCommonOptions;
    ndVector<ndStringBase<char>> m_defineTable;
    unsigned char unk_270[0x20];
    void* m_privateData;
    uint64 m_autoAddBitMask;
    uint64 m_autoRemoveBitMask;
    unsigned int m_csmExcludeMask;
    uint64 m_shaderModelMask_4_0;
    uint64 m_shaderModelMask_4_1;
    uint64 m_shaderModelMask_5_0;
};
FC4_OFFSET(CShaderFamily, m_shaderOptionBitMasks, 0x218);
FC4_OFFSET(CShaderFamily, m_validCommonOptions, 0x258);
FC4_OFFSET(CShaderFamily, m_defineTable, 0x260);
FC4_OFFSET(CShaderFamily, m_privateData, 0x290);
FC4_OFFSET(CShaderFamily, m_csmExcludeMask, 0x2a8);
FC4_OFFSET(CShaderFamily, m_shaderModelMask_5_0, 0x2c0);
