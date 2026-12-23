// CShaderHandlerManager for PC. The original's path isn't known: the PC build's symbols don't name it, so this mirrors
// code/platforms/xenon/graphicstoolbox/shaderframework.
#pragma once
#include "code/graphicstoolbox/shaderframework/shaderhandlermanager.h"

namespace Gear {
template <class T> class LockFreeNodeDispenser;
template <class T, class Dispenser> class LockFreeStack {
public:
    void Push(const T& value);

private:
    void* m_storage[4];
};
}  // namespace Gear

class CShaderHandlerManager : public CShaderHandlerManagerBase {
public:
    typedef Gear::LockFreeStack<uint64, Gear::LockFreeNodeDispenser<uint64>> TShaderIDStack;  // our name

    __forceinline static CShaderHandlerManager* GetInstance() { return ms_instance; }

    virtual void Initialize(const CRenderConfig& config, const CShaderCompileOptions& options);
    void PrefetchShaderHandler(uint64 shaderID);
    // A shader that isn't there yet gives null and is queued for Update to load, unless `load` starts that here.
    CShaderHandler* GetShaderHandler(uint64 shaderID, bool unused, bool load, bool unused2, bool lowPriority);
    void EnableAsynchShaderLoading(bool enable);

protected:
    virtual ~CShaderHandlerManager();
    void LoadShaderHandler(uint64 shaderID);

    FC4_EXTERN_MEMBER CShaderHandlerManager* ms_instance;

private:
    virtual bool GetShaderHandlerFromCache(uint64 shaderID, CShaderInfo& info);
    virtual void ReloadShaderFamily(unsigned int familyIndex);

    CShaderCache::CCacheableData* OnVertexShaderPartLoaded(const CDataBlob& data);
    CShaderCache::CCacheableData* OnPixelShaderPartLoaded(const CDataBlob& data);
    CShaderCache::CCacheableData* OnComputeShaderPartLoaded(const CDataBlob& data);
    CShaderCache::CCacheableData* OnGeometryShaderPartLoaded(const CDataBlob& data);
    CShaderCache::CCacheableData* OnHullShaderPartLoaded(const CDataBlob& data);
    CShaderCache::CCacheableData* OnDomainShaderPartLoaded(const CDataBlob& data);

    template <class ShaderData> __forceinline CShaderCache::CCacheableData* CreateShaderPart(const CDataBlob& data);
    __forceinline CShaderInfo* GetOrCreateInfo(ShaderPair& pair, uint64 shaderID);  // our name
    __forceinline static bool NeedsLoading(const CShaderInfo& info) {                // our name
        return !info.m_failedCompile && !info.m_compiling && !info.m_softInvalid && !info.m_compiled;
    }

    unsigned char unk_108[0x54];
    int m_numFailedShaders;
    unsigned char unk_160[0x40];
    TShaderIDStack m_missingShaderIDs;
    TShaderIDStack m_missingLowPriorityShaderIDs;  // our name

    friend struct ShaderHandlerManagerNativeLayout;
};
struct ShaderHandlerManagerNativeLayout {  // ours
    FC4_OFFSET(CShaderHandlerManager, m_numFailedShaders, 0x15c);
    FC4_OFFSET(CShaderHandlerManager, m_missingShaderIDs, 0x1a0);
    FC4_OFFSET(CShaderHandlerManager, m_missingLowPriorityShaderIDs, 0x1c0);
};
