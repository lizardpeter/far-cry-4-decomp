// CShaderCache: finds a shader's compiled parts by the CRC-32 of its name, loads them and hands them on. docs/shaders.md.
#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/strings/stringid.h"
#include "code/graphicstoolbox/shadercache/shaderloadingstrategy.h"

class IFileSystem;

namespace ShaderPart {
enum Type { Vertex, Pixel, VertexDesc, PixelDesc, Compute, Geometry, Hull, Domain, RenderStates, Dependencies, Count };
// File extensions. 182C14480 is shadercache.cpp's copy.
static const char* const Name[Count] = {"vso", "pso", "vds", "pds", "cso", "gso", "hso", "dso", "rs", "dep"};
}

class CShaderCache {
public:
    class CCacheableData {
    public:
        virtual ~CCacheableData();
        ndStringBase<char> m_filename;
    };
    struct SShaderPartData {
        ShaderPart::Type m_type;
        CCacheableData* m_objectData;
    };
    typedef CSimpleCallback1<void, ndVector<SShaderPartData>&> TShaderLoadCB;                 // our names
    typedef CSimpleCallback1<CCacheableData*, const CDataBlob&> TShaderPartLoadCB;

    // From shader names to the numbers of compiled files, and from those to what was made of them. Shaders with the same
    // code share a file. An index holds NumBanks kinds of part.
    template <int NumBanks> class CIndex {
    public:
        struct SHashIndex {
            CStringID m_nameID;
            unsigned int m_hashValue[NumBanks];  // 16 bits on Xbox 360

            __forceinline SHashIndex() {}
            __forceinline bool operator<(const SHashIndex& other) const { return m_nameID.m_value < other.m_nameID.m_value; }
        };
        struct SHashData {
            unsigned int m_hashValue;
            CCacheableData* m_data;
        };

        void Load(const CDataBlob& data, bool swapEndian, unsigned int bank);
        void Clear();
        void AddEntryInternal(const CStringID& nameID, uint32 dataIndex, unsigned int bank);
        __forceinline ndStringBase<char> GetEntryFilename(const CStringID& nameID, unsigned int bank);
        CCacheableData* GetEntryData(const CStringID& nameID, unsigned int bank) const;
        void SetEntryData(const CStringID& nameID, CCacheableData* data, unsigned int bank);
        __forceinline bool HasEntry(const CStringID& nameID) { return FindEntry(nameID) != m_index.End(); }  // our name

    private:
        SHashIndex* GetEntry(const CStringID& nameID);
        const SHashIndex* GetEntry(const CStringID& nameID) const;
        SHashData* GetData(uint32 hashValue, uint32 bank);
        const SHashData* GetData(uint32 hashValue, uint32 bank) const;
        // GetEntry: out of line in the original for two banks, inlined for one.
        __forceinline SHashIndex* FindEntry(const CStringID& nameID) const;

        ndVector<SHashIndex> m_index;
        ndVector<SHashData> m_data[NumBanks];
    };

    CShaderCache(const char* cachePath, const char* sourcePath, bool useArchive, bool asynchronous, bool readOnly,
                 bool swapEndian);
    ~CShaderCache();

    bool Exists(const CStringID& objectName, uint32 typeBits, uint64 shaderID);
    bool GetData(const CStringID& objectName, uint64 shaderID, const TShaderLoadCB& loadCB, bool isCompute,
                 bool hasGeometry, bool hasTessellation);
    void Update();
    void Reload(bool force);

    __forceinline void EnableAsynchShaderLoading(bool enable) { m_defaultLoadingStrategy = enable ? 1 : 0; }
    __forceinline void AddShaderLoadCB(ShaderPart::Type type, const TShaderPartLoadCB& loadCB) { m_shaderPartLoadCB[type] = loadCB; }

private:
    struct SFileRequest {
        CStringID m_nameID;
        ShaderPart::Type m_type;
        CShaderLoadingStrategy::SFileRequest* m_fileLoadingRequest;
        CShaderLoadingStrategy* m_loadingStrategy;
        uint64 m_shaderID;
    };
    struct SShaderRequest {
        TShaderLoadCB m_loadCB;
        CStringID m_nameID;
        unsigned int m_TypeRequestBits;
    };

    bool LoadPart(ShaderPart::Type type, const CStringID& nameID, uint64 shaderID);

    ndVector<SFileRequest> m_fileRequests;
    ndVector<SShaderRequest> m_shaderRequests;
    IFileSystem* m_fs;
    CShaderLoadingStrategy* m_loadingStrategies[2];  // synchronous, asynchronous
    unsigned int m_defaultLoadingStrategy;
    CIndex<2> m_indexesShared;  // vertex and pixel shaders
    CIndex<1> m_indexes[8];     // the other parts
    TShaderPartLoadCB m_shaderPartLoadCB[ShaderPart::Count];
    ndStringBase<char> m_cachePath;
    uint64 m_timeStamp;
    uint64 m_cacheTimeStamp[ShaderPart::Count];
    unsigned int m_creationThreadID;
    bool m_swapEndian;
    bool m_updateTimeStamp;
    bool m_cacheOnDriveDirty;
    ndVector<SShaderPartData> m_shaderPartsHelper;
    bool m_readOnly;

    static bool s_UpdatesPaused;

    friend struct ShaderCacheLayout;
};
struct ShaderCacheLayout {  // ours
    FC4_OFFSET(CShaderCache, m_indexesShared, 0x40);
    FC4_OFFSET(CShaderCache, m_indexes, 0x70);
    FC4_OFFSET(CShaderCache, m_shaderPartLoadCB, 0x170);
    FC4_OFFSET(CShaderCache, m_cachePath, 0x210);
    FC4_OFFSET(CShaderCache, m_swapEndian, 0x274);
    FC4_OFFSET(CShaderCache, m_shaderPartsHelper, 0x278);
    FC4_SIZE(CShaderCache::SFileRequest, 0x20);
    FC4_SIZE(CShaderCache::SShaderRequest, 0x18);
};
FC4_SIZE(CShaderCache, 0x290);
