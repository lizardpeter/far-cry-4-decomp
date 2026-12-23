#include "code/graphicstoolbox/shadercache/shadercache.h"

class IFileSystem {  // partial
public:
    static IFileSystem* GetInstance();
    virtual void unk_0();
    virtual ~IFileSystem();
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual void unk_28();
    virtual void unk_30();
    virtual void unk_38();
    virtual void unk_40();
    virtual void unk_48();
    virtual bool GetFileTime(const char* filename, uint64* time);  // our name
};
class CHighPerfTimer {
public:
    static uint64 GetTimeValue();
    FC4_EXTERN_MEMBER const uint64 s_kfFrequency;
};
namespace ndStringUtils {
const ndStringBase<char> printf(const char* format, ...);
}
namespace std {
template <class RanIt, class Diff> void _Sort(RanIt first, RanIt last, Diff ideal);  // MSVC 2010's std::sort
}
struct SChunkHeader {
    unsigned int type;  // 'HEAD'
    unsigned int version;
    unsigned int size;  // header included
    unsigned int contentSize;
    unsigned int chunkCount;
};
class CChunkReader_B2L {
public:
    CChunkReader_B2L(const void* data);
    __forceinline const SChunkHeader& GetChunkHeader() const { return m_chunkHeader; }
    __forceinline const void* GetChunkContent() const { return m_contentData; }

private:
    const unsigned char* m_data;
    const unsigned char* m_contentData;
    SChunkHeader m_chunkHeader;
};

bool CShaderCache::s_UpdatesPaused;

// In an unnamed namespace in the original.
unsigned short IndexFileVersionMajor __asm__("?IndexFileVersionMajor@?A0x057db614@@3GA") = 13;
unsigned short IndexFileVersionMinor __asm__("?IndexFileVersionMinor@?A0x057db614@@3GA") = 0;
static const char* const indexFilename = "index.";

static __forceinline bool IsTypeShared(uint32 type) { return type <= ShaderPart::Pixel; }
static __forceinline uint32 GetIndexNoOfType(uint32 type) { return type - ShaderPart::VertexDesc; }
static __forceinline unsigned int SwapEndian(unsigned int v) {
    return v >> 24 | (v & 0xff0000) >> 8 | (v & 0xff00) << 8 | v << 24;
}

// 18015A4E0  code/graphicstoolbox/shadercache/shadercache.cpp:76
ndStringBase<char> GetHashedName(uint64 hash, const char* extension)
    __asm__("?GetHashedName@?A0x057db614@@YA?AV?$ndStringBase@D@@_KPEBD@Z");
ndStringBase<char> GetHashedName(uint64 hash, const char* extension) {
    ndStringBase<char> name;
    name = ndStringUtils::printf("h%02X\\", static_cast<uint32>(hash) & 0x7f);
    name += ndStringUtils::printf("x%08llX%s", hash, extension);
    return name;
}

template <int NumBanks>
__forceinline typename CShaderCache::CIndex<NumBanks>::SHashIndex* CShaderCache::CIndex<NumBanks>::FindEntry(
    const CStringID& nameID) const {
    SHashIndex* i = m_index.m_data;
    SHashIndex* end = i + m_index.Size();
    for (long long count = end - i; count > 0;) {
        long long half = count / 2;
        if (i[half].m_nameID.m_value < nameID.m_value) {
            i += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return i != end && i->m_nameID.m_value == nameID.m_value ? i : end;
}

// 1801542D0  code/graphicstoolbox/shadercache/shadercache.cpp:215
template <int NumBanks>
typename CShaderCache::CIndex<NumBanks>::SHashIndex* CShaderCache::CIndex<NumBanks>::GetEntry(const CStringID& nameID) {
    return FindEntry(nameID);
}

// 180154360  code/graphicstoolbox/shadercache/shadercache.cpp
template <int NumBanks>
typename CShaderCache::CIndex<NumBanks>::SHashData* CShaderCache::CIndex<NumBanks>::GetData(uint32 hashValue, uint32 bank) {
    SHashData* i = m_data[bank].Begin();
    SHashData* end = m_data[bank].End();
    for (long long count = end - i; count > 0;) {
        long long half = count / 2;
        if (i[half].m_hashValue < hashValue) {
            i += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return i != end && i->m_hashValue == hashValue ? i : end;
}

// 1801521F0  code/graphicstoolbox/shadercache/shadercache.cpp:288
template <int NumBanks> void CShaderCache::CIndex<NumBanks>::Clear() {
    m_index.ClearAndFree();
    for (int bank = 0; bank < NumBanks; ++bank) {
        for (SHashData *i = m_data[bank].Begin(), *end = m_data[bank].End(); i != end; ++i)
            delete i->m_data;
        m_data[bank].ClearAndFree();
    }
}

// 18015DBD0 and 18015DB10  code/graphicstoolbox/shadercache/shadercache.cpp:327
template <int NumBanks>
void CShaderCache::CIndex<NumBanks>::AddEntryInternal(const CStringID& nameID, uint32 dataIndex, unsigned int bank) {
    SHashIndex* i = FindEntry(nameID);
    if (i == m_index.End()) {
        SHashIndex entry;  // the other bank's number stays uninitialised
        entry.m_nameID = nameID;
        entry.m_hashValue[bank] = dataIndex;
        m_index.Add(entry);
        std::_Sort(m_index.Begin(), m_index.End(), static_cast<long long>(m_index.End() - m_index.Begin()));
    } else {
        i->m_hashValue[bank] = dataIndex;
    }
}

template <int NumBanks>
__forceinline ndStringBase<char> CShaderCache::CIndex<NumBanks>::GetEntryFilename(const CStringID& nameID, unsigned int bank) {
    SHashIndex* i = NumBanks == 1 ? FindEntry(nameID) : GetEntry(nameID);
    if (i == m_index.End())
        return ndStringBase<char>();
    return GetHashedName(i->m_hashValue[bank], "");
}

// 180157830  code/graphicstoolbox/shadercache/shadercache.cpp:360
template <int NumBanks>
CShaderCache::CCacheableData* CShaderCache::CIndex<NumBanks>::GetEntryData(const CStringID& nameID, unsigned int bank) const {
    const SHashIndex* i = FindEntry(nameID);
    if (i != m_index.End()) {
        const SHashData* data = GetData(i->m_hashValue[bank], bank);
        if (data != m_data[bank].End())
            return data->m_data;
    }
    return nullptr;
}

// 18015CDD0 and 18015CD00  code/graphicstoolbox/shadercache/shadercache.cpp:404
template <int NumBanks>
void CShaderCache::CIndex<NumBanks>::SetEntryData(const CStringID& nameID, CCacheableData* data, unsigned int bank) {
    SHashIndex* i = FindEntry(nameID);
    if (i != m_index.End()) {
        uint32 hashValue = i->m_hashValue[bank];
        SHashData* found = GetData(hashValue, bank);
        ndVector<SHashData>& banked = m_data[bank];
        if (found == banked.End()) {
            SHashData added;
            added.m_hashValue = hashValue;
            added.m_data = data;
            banked.Add(added);
            std::_Sort(banked.Begin(), banked.End(), static_cast<long long>(banked.End() - banked.Begin()));
        } else {
            found->m_data = data;
        }
    }
}

// 18015EEB0 and 18015ECE0  code/graphicstoolbox/shadercache/shadercache.cpp:425
template <int NumBanks>
void CShaderCache::CIndex<NumBanks>::Load(const CDataBlob& data, bool swapEndian, unsigned int bank) {
    const unsigned int* i = static_cast<const unsigned int*>(data.m_data);
    if (data.m_size == 0)
        return;
    unsigned int size = *i++;
    if (swapEndian)
        size = SwapEndian(size);
    if (size != data.m_size)
        return;

    const unsigned int version = IndexFileVersionMajor << 16 | IndexFileVersionMinor;
    if (swapEndian) {
        CChunkReader_B2L chunk(i);
        if (chunk.GetChunkHeader().version != version)
            return;
        i = static_cast<const unsigned int*>(chunk.GetChunkContent());
    } else {
        const SChunkHeader* header = reinterpret_cast<const SChunkHeader*>(i);
        if (header->version != version)
            return;
        i = reinterpret_cast<const unsigned int*>(reinterpret_cast<const unsigned char*>(header)
                                                  + (static_cast<uint64>(header->size) - header->contentSize));
    }

    unsigned int count = *i++;
    if (swapEndian)
        count = SwapEndian(count);
    if (m_index.Size() == 0) {
        m_index.Reserve(count);
        for (; count; --count) {
            unsigned int nameID = *i++;
            if (swapEndian)
                nameID = SwapEndian(nameID);
            unsigned int dataIndex = *i++;
            if (swapEndian)
                dataIndex = SwapEndian(dataIndex);
            SHashIndex entry;  // the other bank's number stays uninitialised
            entry.m_nameID = nameID;
            entry.m_hashValue[bank] = dataIndex;
            m_index.Add(entry);
        }
        std::_Sort(m_index.Begin(), m_index.End(), static_cast<long long>(m_index.End() - m_index.Begin()));
    } else {
        for (; count; --count) {
            unsigned int nameID = *i++;
            if (swapEndian)
                nameID = SwapEndian(nameID);
            unsigned int dataIndex = *i++;
            if (swapEndian)
                dataIndex = SwapEndian(dataIndex);
            AddEntryInternal(nameID, dataIndex, bank);
        }
    }
}

// 18015F1A0  code/graphicstoolbox/shadercache/shadercache.cpp:651
void CShaderCache::Reload(bool force) {
    for (uint32 type = 0; type < ShaderPart::Count; ++type) {
        ndStringBase<char> filename(m_cachePath);
        filename.Append(indexFilename);
        filename.Append(ShaderPart::Name[type]);
        CShaderLoadingStrategy::SFileRequest* request = m_loadingStrategies[0]->LoadFile(filename.m_container.CStr());
        if (request) {
            uint64 time = 0;
            IFileSystem* fs = m_fs ? m_fs : IFileSystem::GetInstance();
            fs->GetFileTime(filename.m_container.CStr(), &time);
            if (force || m_cacheTimeStamp[type] != time) {
                m_cacheTimeStamp[type] = time;
                if (IsTypeShared(type))
                    m_indexesShared.Load(request->m_data, m_swapEndian, type);
                else
                    m_indexes[GetIndexNoOfType(type)].Load(request->m_data, m_swapEndian, 0);
            }
            m_loadingStrategies[0]->DestroyRequest(request, true);
        }
    }
}

// 180158950  code/graphicstoolbox/shadercache/shadercache.cpp:1095
bool CShaderCache::Exists(const CStringID& objectName, uint32 typeBits, uint64) {
    for (uint32 type = 0; type < ShaderPart::Count; ++type) {
        if (typeBits & 1u << type) {
            if (IsTypeShared(type)) {
                if (!m_indexesShared.HasEntry(objectName))
                    return false;
            } else if (!m_indexes[GetIndexNoOfType(type)].HasEntry(objectName)) {
                return false;
            }
        }
    }
    return true;
}

// 18015B480  code/graphicstoolbox/shadercache/shadercache.cpp:1150
bool CShaderCache::LoadPart(ShaderPart::Type type, const CStringID& nameID, uint64 shaderID) {
    ndStringBase<char> filename;
    if (IsTypeShared(type))
        filename = m_indexesShared.GetEntryFilename(nameID, type);
    else
        filename = m_indexes[GetIndexNoOfType(type)].GetEntryFilename(nameID, 0);
    if (filename.Empty())
        return false;

    ndStringBase<char> path(m_cachePath);
    path += filename;
    path.Append(".");
    path.Append(ShaderPart::Name[type]);

    SFileRequest fileRequest;
    fileRequest.m_nameID = nameID;
    fileRequest.m_type = type;
    fileRequest.m_loadingStrategy = m_loadingStrategies[m_defaultLoadingStrategy];
    fileRequest.m_fileLoadingRequest = fileRequest.m_loadingStrategy->LoadFile(path.m_container.CStr());
    fileRequest.m_shaderID = shaderID;
    if (fileRequest.m_fileLoadingRequest)
        m_fileRequests.Add(fileRequest);
    return true;
}

// 18015BC80  code/graphicstoolbox/shadercache/shadercache.cpp:1196
bool CShaderCache::GetData(const CStringID& objectName, uint64 shaderID, const TShaderLoadCB& loadCB, bool isCompute,
                           bool hasGeometry, bool hasTessellation) {
    SShaderRequest request;
    request.m_loadCB = loadCB;
    request.m_nameID = objectName;
    request.m_TypeRequestBits = 0;
    for (uint32 type = 0; type < ShaderPart::Count; ++type) {
        if (isCompute ? type != ShaderPart::Compute && type != ShaderPart::Dependencies : type == ShaderPart::Compute)
            continue;
        if (!hasTessellation && (type == ShaderPart::Hull || type == ShaderPart::Domain))
            continue;
        if (!hasGeometry && type == ShaderPart::Geometry)
            continue;
        if (!m_shaderPartLoadCB[type].IsValid())
            continue;

        CCacheableData* data;
        if (IsTypeShared(type))
            data = m_indexesShared.GetEntryData(request.m_nameID, type);
        else
            data = m_indexes[GetIndexNoOfType(type)].GetEntryData(request.m_nameID, 0);
        if (data || LoadPart(static_cast<ShaderPart::Type>(type), request.m_nameID, shaderID))
            request.m_TypeRequestBits |= 1u << type;
    }
    new (m_shaderRequests.InlineMoreItems(m_shaderRequests.End(), 1)) SShaderRequest(request);
    return true;
}

// The counter is a static of Update that a debugger can watch.
uint32 s_currentFrame __asm__("?currentFrame@?CO@??Update@CShaderCache@@QEAAXXZ@4KA") = 0;

// 18015D190  code/graphicstoolbox/shadercache/shadercache.cpp:1247
void CShaderCache::Update() {
    if (s_UpdatesPaused)
        return;

    const uint64 maxTime = CHighPerfTimer::s_kfFrequency * 20 / 1000;  // 20 ms, checked before each item
    const uint64 startTime = CHighPerfTimer::GetTimeValue();
    for (CShaderLoadingStrategy* strategy : m_loadingStrategies)
        strategy->Update();

    // Parts whose file has arrived. Newest first.
    for (int i = static_cast<int>(m_fileRequests.Size()) - 1; i >= 0; --i) {
        if (CHighPerfTimer::GetTimeValue() - startTime > maxTime)
            return;
        SFileRequest& fileRequest = m_fileRequests[i];
        if (fileRequest.m_loadingStrategy->IsReady(fileRequest.m_fileLoadingRequest)) {
            // A part that can't be made leaves its request in place, to be tried again at the next update.
            CCacheableData* data = m_shaderPartLoadCB[fileRequest.m_type](fileRequest.m_fileLoadingRequest->m_data);
            if (data) {
                if (IsTypeShared(fileRequest.m_type))
                    m_indexesShared.SetEntryData(fileRequest.m_nameID, data, fileRequest.m_type);
                else
                    m_indexes[GetIndexNoOfType(fileRequest.m_type)].SetEntryData(fileRequest.m_nameID, data, 0);
                fileRequest.m_loadingStrategy->DestroyRequest(fileRequest.m_fileLoadingRequest, true);
                m_fileRequests.LessItemsCopy(m_fileRequests.Begin() + i, 1);
            }
        }
    }

    // Shaders that have all their parts.
    for (int i = static_cast<int>(m_shaderRequests.Size()) - 1; i >= 0; --i) {
        if (CHighPerfTimer::GetTimeValue() - startTime > maxTime)
            return;
        SShaderRequest& shaderRequest = m_shaderRequests[i];
        if (m_shaderPartsHelper.Size())
            m_shaderPartsHelper.LessItemsCopy(m_shaderPartsHelper.Begin(), m_shaderPartsHelper.Size());
        bool ready = true;
        for (uint32 type = 0; type < ShaderPart::Count; ++type) {
            if (shaderRequest.m_TypeRequestBits & 1u << type) {
                CCacheableData* data;
                if (IsTypeShared(type))
                    data = m_indexesShared.GetEntryData(shaderRequest.m_nameID, type);
                else
                    data = m_indexes[GetIndexNoOfType(type)].GetEntryData(shaderRequest.m_nameID, 0);
                if (!data) {
                    ready = false;
                    break;
                }
                SShaderPartData* part = m_shaderPartsHelper.InlineMoreItems(m_shaderPartsHelper.End(), 1);
                part->m_type = static_cast<ShaderPart::Type>(type);
                part->m_objectData = data;
            }
        }
        if (ready) {
            shaderRequest.m_loadCB(m_shaderPartsHelper);
            m_shaderRequests.LessItemsCopy(m_shaderRequests.Begin() + i, 1);
        }
    }
    ++s_currentFrame;
}

// What the original has out of line and no caller above needs.
template void CShaderCache::CIndex<2>::Clear();
template CShaderCache::CIndex<2>::SHashIndex* CShaderCache::CIndex<2>::GetEntry(const CStringID&);
template CShaderCache::CIndex<1>::SHashData* CShaderCache::CIndex<1>::GetData(uint32, uint32);
template CShaderCache::CCacheableData* CShaderCache::CIndex<1>::GetEntryData(const CStringID&, unsigned int) const;
template void CShaderCache::CIndex<1>::AddEntryInternal(const CStringID&, uint32, unsigned int);
template void CShaderCache::CIndex<2>::AddEntryInternal(const CStringID&, uint32, unsigned int);
