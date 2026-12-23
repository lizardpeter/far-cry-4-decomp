#include "code/graphicstoolbox/shaderframework/shaderhandlermanager.h"
#include "code/graphicstoolbox/shaderframework/tokenizer.h"

// In an unnamed namespace in the original.
class CDefinesTokenizer : public CTokenizer {
public:
    __forceinline CDefinesTokenizer() {
        m_tokens.m_data = nullptr;
        *reinterpret_cast<uint64*>(&m_tokens.m_properties) = 0;
    }
    __forceinline ~CDefinesTokenizer() { m_tokens.ClearAndFree(); }

    ndVector<ndStringBase<char>> m_tokens;

private:
    // 18015D7B0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:41
    virtual void OnToken(const ndStringBase<char>& token)
        __asm__("?OnToken@CDefinesTokenizer@?A0x057db614@@EEAAXAEBV?$ndStringBase@D@@@Z") {
        new (m_tokens.AddUninitialized()) ndStringBase<char>(token);
    }
};

static __forceinline int GetBitsNeeded(int maxValue) {
    int bits = 1;
    if (maxValue > 0) {
        const unsigned int values = maxValue + 1;
        bits = 32;
        for (unsigned int limit = ~0u; values < limit; limit >>= 1)
            --bits;
        ++bits;
    }
    return bits;
}

// 18014DC00  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:72
CShaderCompileOptions::CShaderCompileOptions() : m_source(eSource_0), m_useCache(false), m_remoteCache(false) {
    m_server[0] = 0;
}

// 180151BA0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:259
void CShaderHandlerManagerBase::ResetShaderFamilyOptions() {
    for (CShaderFamily **i = m_shaderFamilies.Begin(), **end = m_shaderFamilies.End(); i != end; ++i) {
        (*i)->m_autoAddBitMask = 0;
        (*i)->m_autoRemoveBitMask = 0;
    }
}

// 18014E630  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:726
const CShaderFamily& CShaderHandlerManagerBase::GetShaderFamily(uint64 shaderID) const { return Family(shaderID); }

// 18014F9C0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:804
const char* CShaderHandlerManagerBase::GetShaderFamilyName(uint64 shaderID) const {
    uint32 index = GetShaderFamilyIndex(shaderID);
    if (index < m_shaderFamilies.Size())
        return m_shaderFamilies[index]->m_nameString.m_container.CStr();
    return nullptr;
}

__forceinline const CShaderOption* CShaderHandlerManagerBase::FindOption(uint64 shaderID, const char* name) const {
    CStringID nameID;
    nameID.SetContent(name, false, false);
    if (shaderID) {
        auto& options = const_cast<CShaderFamily&>(Family(shaderID)).m_shaderOptionBitMasks;
        auto i = options.Find(nameID);
        if (i != options.End())
            return &i->second;
    }
    return nullptr;
}

// 180156EE0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:817
const CShaderOption* CShaderHandlerManagerBase::GetShaderOption(uint64 shaderID, const char* name, bool) const {
    return FindOption(shaderID, name);
}

// 180158CF0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp
uint64 CShaderHandlerManagerBase::GetShaderOptionBitMask(uint64 shaderID, const char* name, bool) const {
    const CShaderOption* option = FindOption(shaderID, name);
    return option ? 1ull << option->m_bitShift : 0;
}

// 180158DA0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:868
uint32 CShaderHandlerManagerBase::GetShaderOptionBitShift(uint64 shaderID, const char* name, bool) const {
    const CShaderOption* option = FindOption(shaderID, name);
    return option ? option->m_bitShift : ~0u;
}

// 180156FF0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:885
uint32 CShaderHandlerManagerBase::GetShaderOptionMaxValue(uint64 shaderID, const char* name, bool silent) const {
    const CShaderOption* option = GetShaderOption(shaderID, name, silent);
    return option ? option->m_maxValue : 0;
}

// 18014E650  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:920
uint64 CShaderHandlerManagerBase::MakeCommonShaderID(uint64 shaderID, uint32 commonOptionBitShift) const {
    if (commonOptionBitShift == ~0u)
        return shaderID;
    uint64 validBits = Family(shaderID).m_validBitMaskForEachBit[commonOptionBitShift];
    return validBits ? (validBits & shaderID) | 1ull << commonOptionBitShift : 0;
}

// 18014F9F0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:947
uint64 CShaderHandlerManagerBase::GetCommonOptionBitMask(const char* name) const {
    for (uint32 i = 0; i < m_commonOptions.Size(); ++i) {
        if (strcmp(name, m_commonOptions[i].m_name.m_container.CStr()) == 0)
            return 1ull << (i + ms_shaderOptionBitOffset);
    }
    return 0;
}

// 18014FA80  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:963
uint32 CShaderHandlerManagerBase::GetCommonOptionBitShift(const char* name) const {
    for (uint32 i = 0; i < m_commonOptions.Size(); ++i) {
        if (strcmp(name, m_commonOptions[i].m_name.m_container.CStr()) == 0)
            return i + ms_shaderOptionBitOffset;
    }
    return ~0u;
}

// 18014E690  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:980
uint64 CShaderHandlerManagerBase::FilterCommonOptions(uint64 shaderID) const { return Filter(shaderID); }

// 180153F30  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:1013
bool CShaderHandlerManagerBase::HasDefine(uint64 shaderID, const char* define) const {
    const ndVector<ndStringBase<char>>& defines = Family(shaderID).m_defineTable;
    const ndStringBase<char>* i = defines.Begin();
    const ndStringBase<char>* end = defines.End();
    while (i != end && strcmp(i->m_container.CStr(), define) != 0)
        ++i;
    return i != end;
}

// 180158E40  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:1252
uint64 CShaderHandlerManagerBase::GetBitMask(const char* defines, uint64 shaderID, bool fullOptionMask, bool silent) {
    CDefinesTokenizer tokenizer;
    tokenizer.TokenizeString(defines, "\r\n\t ,", "");
    uint64 mask = 0;
    for (ndStringBase<char>*i = tokenizer.m_tokens.Begin(), *end = tokenizer.m_tokens.End(); i != end; ++i) {
        const char* name = i->m_container.CStr();
        const CShaderOption* option = FindOption(shaderID, name);
        if (!option || option->m_maxValue == -1 || option->m_maxValue == 0) {
            mask |= GetShaderOptionBitMask(shaderID, name, silent);
        } else if (fullOptionMask) {
            uint64 values = (1ull << GetBitsNeeded(option->m_maxValue)) - 1;
            mask |= values << GetShaderOptionBitShift(shaderID, name, silent);
        }
    }
    return mask;
}

// 18014DC20  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:1339
bool CShaderHandlerManagerBase::IsLoadingShadersFromArchive() const {
    return m_shaderCompileOptions.m_source == CShaderCompileOptions::eSource_Archive;
}

// 18014E6C0  code/graphicstoolbox/shaderframework/shaderhandlermanager.cpp:1437
uint32 CShaderHandlerManagerBase::GetCsmExclusionMask(uint64 shaderID) const { return Family(shaderID).m_csmExcludeMask; }
