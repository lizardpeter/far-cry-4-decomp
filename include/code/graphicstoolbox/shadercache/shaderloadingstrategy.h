// How the shader cache gets the bytes of a compiled shader: at once from the shader archive, or streamed.
#pragma once
#include "fc4_emit.h"
#include "code/core/mem/dunianew.h"
#include "code/core/streaming/streamingrequest.h"
#include "code/graphicstoolbox/datablob.h"
#include "external/gear/container/rbtree.h"

class CShaderLoadingStrategy {
public:
    DUNIA_NEW

    struct SFileRequest {
        CDataBlob m_data;
    };

    virtual ~CShaderLoadingStrategy() {;}  // not {}: clang would leave the derived vtable in place, the original does not
    virtual SFileRequest* LoadFile(const char* filename) = 0;
    virtual bool IsReady(SFileRequest* request) = 0;
    virtual void DestroyRequest(SFileRequest* request, bool destroyData) = 0;
    virtual void Update() {}
    virtual void ReInit() {}
    virtual void Stop() {}
};

class CShaderLoadingStrategySynchronous : public CShaderLoadingStrategy {
public:
    __forceinline CShaderLoadingStrategySynchronous() : m_loadingReady(true) {}
    virtual bool IsReady(SFileRequest* request);
    virtual void DestroyRequest(SFileRequest* request, bool destroyData);
    virtual void ReInit() {}
    virtual void Stop() {}

protected:
    bool m_loadingReady;
};
FC4_SIZE(CShaderLoadingStrategySynchronous, 0x10);

class CShaderLoadingStrategySynchronousArchive : public CShaderLoadingStrategySynchronous {
public:
    // Emit the concrete vtable and its deleting destructor (18014DD20), folded with the abstract base's.
#ifndef FC4_ENHANCED
    FC4_EMIT __forceinline CShaderLoadingStrategySynchronousArchive() {}
#endif
    virtual SFileRequest* LoadFile(const char* filename);
};

class CShaderLoadingStrategyAsynchronous : public CShaderLoadingStrategy {
public:
    struct SAsynchFileRequest : SFileRequest {};

    __forceinline CShaderLoadingStrategyAsynchronous() {}
    virtual ~CShaderLoadingStrategyAsynchronous();
    virtual SFileRequest* LoadFile(const char* filename);
    virtual bool IsReady(SFileRequest* request);
    virtual void DestroyRequest(SFileRequest* request, bool destroyData);

private:
    static void StreamingCallback(const StreamingRequest& sr);

    ndMap<CPathID, SAsynchFileRequest*> m_fileContents;
    static unsigned int m_numActiveRequests;
    static bool s_lowPriorityLoading;
};
FC4_SIZE(CShaderLoadingStrategyAsynchronous, 0x38);
