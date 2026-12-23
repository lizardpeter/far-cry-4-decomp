#include "code/core/mem/dunianew.h"
#include "code/graphicstoolbox/shadercache/shaderloadingstrategy.h"

class IFile {  // partial
public:
    virtual ~IFile();
    virtual const void* GetHierarchyInfo() const;
    virtual uint32 Read(void* buffer, uint32 size);
    virtual uint32 Write(const void* buffer, uint32 size);
    virtual long long Seek(long long offset, int mode);
    virtual uint64 GetSize();
};
class CNomadArchive {
protected:
    IFile* FileOpen(const CPathID& path, bool useDecompressedFile);
    friend class CShaderLoadingStrategySynchronousArchive;
};
class CNomadArchiveManager {  // partial
public:
    __forceinline static CNomadArchiveManager* GetInstance() { return ms_instance; }
    __forceinline CNomadArchive* GetShadersObjArchive() const { return m_shadersObj; }  // GetArchive(eArchiveTypeShadersObj)

    unsigned char unk_0[0xab0];
    CNomadArchive* m_shadersObj;
    FC4_EXTERN_MEMBER CNomadArchiveManager* ms_instance;
};
FC4_OFFSET(CNomadArchiveManager, m_shadersObj, 0xab0);

class CRequestManager {
public:
    void ShutdownThreads();
    __forceinline static CRequestManager* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CRequestManager* ms_instance;
};

unsigned int CShaderLoadingStrategyAsynchronous::m_numActiveRequests;
bool CShaderLoadingStrategyAsynchronous::s_lowPriorityLoading;

__forceinline bool operator<(const CPathID& a, const CPathID& b) { return a.m_value < b.m_value; }

// 18014DBC0  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:51
bool CShaderLoadingStrategySynchronous::IsReady(SFileRequest* request) { return request != nullptr; }

// 1801513D0  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:64
void CShaderLoadingStrategySynchronous::DestroyRequest(SFileRequest* request, bool destroyData) {
    if (request) {
        if (destroyData)
            request->m_data.Free();
        request->m_data.Free();
        CMemMng::NFree(request);
    }
}

// 18014F760  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:126
CShaderLoadingStrategy::SFileRequest* CShaderLoadingStrategySynchronousArchive::LoadFile(const char* filename) {
    CNomadArchive* archive = CNomadArchiveManager::GetInstance()->GetShadersObjArchive();
    if (!archive)
        return nullptr;
    IFile* file = archive->FileOpen(CPathID(filename), false);
    if (!file)
        return nullptr;
    uint32 size = static_cast<uint32>(file->GetSize());
    SFileRequest* request = new (CMemMng::NMalloc(sizeof(SFileRequest), 0)) SFileRequest;
    if (size) {
        // Not owned: the callback that builds the shader part takes the memory over.
        request->m_data.AllocateAligned(size, false, 16);
        file->Read(request->m_data.m_data, size);
    }
    delete file;
    return request;
}

// 180156D60  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:198
CShaderLoadingStrategyAsynchronous::~CShaderLoadingStrategyAsynchronous() {
    CRequestManager::GetInstance()->ShutdownThreads();
    for (auto i = m_fileContents.Begin(); i != m_fileContents.End(); ++i)
        i->second->m_data.Free();
}

// 180158A70  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:211
CShaderLoadingStrategy::SFileRequest* CShaderLoadingStrategyAsynchronous::LoadFile(const char* filename) {
    CPathID pathID(filename);
    if (m_fileContents.Find(pathID) != m_fileContents.End())
        return nullptr;

    SAsynchFileRequest* request = new (CMemMng::NMalloc(sizeof(SAsynchFileRequest), 0)) SAsynchFileRequest;
    StreamingRequest sr(pathID, StreamingCallback, CStringID(0xF85F9B1E), nullptr, 0);  // "Shader"
    if (s_lowPriorityLoading)
        sr.SetPriority(2);
    sr.SetUserData(request);
    if (StreamingManager::Instance().RequestStreaming(sr)) {
        m_fileContents[pathID] = request;
        ++m_numActiveRequests;
        return request;
    }
    request->~SAsynchFileRequest();
    CMemMng::NFree(request);
    return nullptr;
}

// 18014E420  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:250
void CShaderLoadingStrategyAsynchronous::StreamingCallback(const StreamingRequest& sr) {
    SAsynchFileRequest* request = static_cast<SAsynchFileRequest*>(sr.GetUserData());
    request->m_data.Assign(sr.GetMemory(), sr.GetMemorySize());
    sr.DoNotFreeMemory();
    request->m_data.AssumeOwnership(true);
    --m_numActiveRequests;
}

// 18014E450  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:265
bool CShaderLoadingStrategyAsynchronous::IsReady(SFileRequest* request) { return request && request->m_data.m_data; }

// 180151430  code/graphicstoolbox/shadercache/shaderloadingstrategy.cpp:275
void CShaderLoadingStrategyAsynchronous::DestroyRequest(SFileRequest* request, bool destroyData) {
    if (!request)
        return;
    for (auto i = m_fileContents.Begin(); i != m_fileContents.End(); ++i) {
        SAsynchFileRequest* found = i->second;
        if (found == request) {
            if (destroyData)
                found->m_data.Free();
            found->m_data.Assign(nullptr, 0);
            m_fileContents.Erase(i);  // the request itself isn't freed
            return;
        }
    }
}
