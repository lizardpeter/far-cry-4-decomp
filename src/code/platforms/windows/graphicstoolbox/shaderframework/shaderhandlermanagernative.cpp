// The path is ours: see the header.
#include "code/platforms/windows/graphicstoolbox/shaderframework/shaderhandlermanagernative.h"
#include "code/platforms/windows/graphicstoolbox/shaderframework/shaderdatanative.h"

class CHighPerfTimer {
public:
    static uint64 GetTimeValue();
    FC4_EXTERN_MEMBER const double s_kfPeriod;
};
class CRequestManager {  // partial
public:
    __forceinline static CRequestManager* GetInstance() { return ms_instance; }
    __forceinline bool IsInLoadingPhase() const { return m_inLoadingPhase > 0; }

protected:
    unsigned char unk_0[0x9c];
    int m_inLoadingPhase;
    FC4_EXTERN_MEMBER CRequestManager* ms_instance;
};

// 18014E6E0  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:410
void CShaderHandlerManager::EnableAsynchShaderLoading(bool enable) { m_shaderCache->EnableAsynchShaderLoading(enable); }

// Meant to spread the creation of shaders over frames. The sum is in seconds, so in practice this is never true.
__forceinline bool CShaderHandlerManagerBase::ShouldThrottlePartLoading() const {
    const float maxTime = CRequestManager::GetInstance()->IsInLoadingPhase() ? 15.0f : 1.0f;
    return m_PartCreationTimeThisFrame > maxTime;
}

// Null leaves the part's file with the cache, which asks again in its next Update.
template <class ShaderData>
__forceinline CShaderCache::CCacheableData* CShaderHandlerManager::CreateShaderPart(const CDataBlob& data) {
    if (ShouldThrottlePartLoading())
        return nullptr;
    const uint64 startTime = CHighPerfTimer::GetTimeValue();
    ShaderData* shaderData = new (CMemMng::NMalloc(sizeof(ShaderData), 0)) ShaderData;
    shaderData->Initialize(static_cast<const uint32*>(data.m_data), data.m_size);
    const uint64 elapsed = CHighPerfTimer::GetTimeValue() - startTime;
    m_PartCreationTimeThisFrame += static_cast<float>(static_cast<double>(elapsed) * CHighPerfTimer::s_kfPeriod);
    return shaderData;
}

// 18014E700  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:469
CShaderCache::CCacheableData* CShaderHandlerManager::OnVertexShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CVertexShaderData>(data);
}

// 18014E7D0  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:484
CShaderCache::CCacheableData* CShaderHandlerManager::OnPixelShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CPixelShaderData>(data);
}

// 18014E8A0
CShaderCache::CCacheableData* CShaderHandlerManager::OnComputeShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CComputeShaderData>(data);
}

// 18014E970
CShaderCache::CCacheableData* CShaderHandlerManager::OnGeometryShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CGeometryShaderData>(data);
}

// 18014EA40
CShaderCache::CCacheableData* CShaderHandlerManager::OnHullShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CHullShaderData>(data);
}

// 18014EB10
CShaderCache::CCacheableData* CShaderHandlerManager::OnDomainShaderPartLoaded(const CDataBlob& data) {
    return CreateShaderPart<CDomainShaderData>(data);
}

// 180159000  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:643
void CShaderHandlerManager::PrefetchShaderHandler(uint64 shaderID) {
    if (shaderID && m_shaderCompileOptions.m_source != CShaderCompileOptions::eSource_2)
        GetShaderHandler(shaderID, false, false, false, false);
}

__forceinline CShaderHandlerManagerBase::CShaderInfo* CShaderHandlerManager::GetOrCreateInfo(ShaderPair& pair, uint64 shaderID) {
    if (!pair.second) {
        pair.second = new (CMemMng::NMalloc(sizeof(CShaderInfo), 0)) CShaderInfo;
        if (Family(shaderID).m_privateData)
            pair.second->m_softInvalid = true;
    }
    return pair.second;
}

// 1801572B0  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:658
void CShaderHandlerManager::LoadShaderHandler(uint64 shaderID) {
    shaderID = Filter(shaderID);
    ShaderPair* pair = FindShaderID(shaderID);
    if (pair != m_shaders.End()) {
        CShaderInfo* info = GetOrCreateInfo(*pair, shaderID);
        if (NeedsLoading(*info))
            GetShaderHandlerFromCache(shaderID, *info);
    }
}

// 180157100  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:733
CShaderHandler* CShaderHandlerManager::GetShaderHandler(uint64 shaderID, bool, bool load, bool, bool lowPriority) {
    shaderID = Filter(shaderID);
    ShaderPair* pair = FindShaderID(shaderID);
    if (pair == m_shaders.End())
        return nullptr;

    if (!pair->second && !load) {
        _InterlockedIncrement(&m_shaderNotReadyCounter);
        (lowPriority ? m_missingLowPriorityShaderIDs : m_missingShaderIDs).Push(shaderID);
        return nullptr;
    }
    CShaderInfo* info = GetOrCreateInfo(*pair, shaderID);
    if (NeedsLoading(*info) && load) {
        // The Xbox 360 build compiles the shader when the cache doesn't have it; here the cache is asked again.
        if (!GetShaderHandlerFromCache(shaderID, *info))
            GetShaderHandlerFromCache(shaderID, *info);
    }
    if (info->m_shaderHandler && info->m_quarantineCount == 0) {
        if (info->m_softInvalid)
            _InterlockedIncrement(&m_shaderNotReadyCounter);
        return info->m_shaderHandler;
    }
    _InterlockedIncrement(&m_shaderNotReadyCounter);
    m_missingShaderIDs.Push(shaderID);
    return nullptr;
}

// 18014FC20  code/platforms/xenon/graphicstoolbox/shaderframework/shaderhandlermanagernative.cpp:911
void CShaderHandlerManager::ReloadShaderFamily(unsigned int familyIndex) {
    for (ShaderPair *i = m_shaders.Begin(), *end = m_shaders.End(); i != end; ++i) {
        CShaderInfo* info = i->second;
        if (info && GetShaderFamilyIndex(i->first) == familyIndex) {
            info->m_softInvalid = true;
            if (info->m_failedCompile)
                --m_numFailedShaders;
            info->m_failedCompile = false;
        }
    }
}
