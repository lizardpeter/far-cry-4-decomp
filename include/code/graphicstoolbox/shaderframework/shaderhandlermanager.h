// The shaders, by ID: which exist, which are loaded, and how options map to bits of the ID. docs/shaders.md.
#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/graphicstoolbox/shadercache/shadercache.h"
#include "code/graphicstoolbox/shaderhandler/shaderfamily.h"

class CRenderConfig;
class CShaderHandler;

class CShaderCompileOptions {
public:
    enum EShaderSource { eSource_0, eSource_Archive, eSource_2, eSource_Remote };  // our names

    CShaderCompileOptions();

    EShaderSource m_source;
    bool m_useCache;
    bool m_remoteCache;
    char m_server[1];  // 64 on Xbox 360
};

class CShaderHandlerManagerBase {
public:
    struct SCommonShaderOption {
        ndStringBase<char> m_name;
        int m_maxValue;
    };
    class CShaderInfoBase {
    public:
        __forceinline CShaderInfoBase()
            : m_shaderHandler(nullptr), m_dirty(false), m_compiled(false), m_compiling(false), m_softInvalid(false),
              m_failedCompile(false), m_reported(false) {}

        CShaderHandler* m_shaderHandler;
        bool m_dirty : 1;
        bool m_compiled : 1;
        bool m_compiling : 1;  // or loading
        bool m_softInvalid : 1;
        bool m_failedCompile : 1;
        bool m_reported : 1;
    };
    class CShaderInfo : public CShaderInfoBase {
    public:
        __forceinline CShaderInfo() : m_quarantineCount(0) {}

        unsigned char m_quarantineCount;  // our name: the handler isn't used until this has counted down
    };
    struct ShaderPair {
        uint64 first;
        CShaderInfo* second;
    };

    static const uint64 ms_shaderFamilyBitMask = 0x1ff;
    static const uint32 ms_shaderOptionBitOffset = 9;

    uint64 GetBitMask(const char* defines, uint64 shaderID, bool fullOptionMask, bool silent);
    bool HasDefine(uint64 shaderID, const char* define) const;
    uint64 GetShaderOptionBitMask(uint64 shaderID, const char* name, bool silent) const;
    uint32 GetShaderOptionBitShift(uint64 shaderID, const char* name, bool silent) const;
    uint32 GetShaderOptionMaxValue(uint64 shaderID, const char* name, bool silent) const;
    uint64 GetCommonOptionBitMask(const char* name) const;
    uint32 GetCommonOptionBitShift(const char* name) const;
    uint64 FilterCommonOptions(uint64 shaderID) const;
    uint64 MakeCommonShaderID(uint64 shaderID, uint32 commonOptionBitShift) const;
    const char* GetShaderFamilyName(uint64 shaderID) const;
    void ResetShaderFamilyOptions();
    uint32 GetCsmExclusionMask(uint64 shaderID) const;
    const CShaderFamily& GetShaderFamily(uint64 shaderID) const;
    bool IsLoadingShadersFromArchive() const;

protected:
    virtual ~CShaderHandlerManagerBase();

public:
    virtual void Initialize(const CRenderConfig& config, const CShaderCompileOptions& options);

protected:
    const CShaderOption* GetShaderOption(uint64 shaderID, const char* name, bool silent) const;

    __forceinline static uint32 GetShaderFamilyIndex(uint64 shaderID) {
        return (static_cast<uint32>(shaderID) & static_cast<uint32>(ms_shaderFamilyBitMask)) - 1;
    }
    __forceinline const CShaderFamily& Family(uint64 shaderID) const {  // our name: GetShaderFamily, inlined
        return *m_shaderFamilies[GetShaderFamilyIndex(shaderID)];
    }
    __forceinline const CShaderOption* FindOption(uint64 shaderID, const char* name) const;  // GetShaderOption, inlined
    __forceinline bool ShouldThrottlePartLoading() const;  // inlined in every caller on PC
    __forceinline uint64 Filter(uint64 shaderID) const {                                       // FilterCommonOptions
        return shaderID ? Family(shaderID).m_validCommonOptions & shaderID : 0;
    }
    __forceinline ShaderPair* FindShaderID(uint64 shaderID) {
        ShaderPair* i = m_shaders.Begin();
        ShaderPair* end = m_shaders.End();
        for (long long count = end - i; count > 0;) {
            long long half = count / 2;
            if (i[half].first < shaderID) {
                i += half + 1;
                count -= half + 1;
            } else {
                count = half;
            }
        }
        return i != end && i->first == shaderID ? i : end;
    }

private:
    virtual bool GetShaderHandlerFromCache(uint64 shaderID, CShaderInfo& info);
    virtual void ReloadShaderFamily(unsigned int familyIndex);

protected:
    long m_shaderNotReadyCounter;
    CShaderCache* m_shaderCache;
    bool m_isPreloading;
    unsigned char unk_20[0x10];
    ndVector<ShaderPair> m_shaders;  // every variation there is, by ID
    ndVector<CShaderFamily*> m_shaderFamilies;
    unsigned char unk_50[0x10];
    ndVector<SCommonShaderOption> m_commonOptions;
    unsigned char unk_70[0x10];
    CShaderCompileOptions m_shaderCompileOptions;
    unsigned char unk_88[0x78];
    float m_PartCreationTimeThisFrame;

    friend struct ShaderHandlerManagerLayout;
};
struct ShaderHandlerManagerLayout {  // ours
    FC4_OFFSET(CShaderHandlerManagerBase, m_shaderCache, 0x10);
    FC4_OFFSET(CShaderHandlerManagerBase, m_shaders, 0x30);
    FC4_OFFSET(CShaderHandlerManagerBase, m_commonOptions, 0x60);
    FC4_OFFSET(CShaderHandlerManagerBase, m_shaderCompileOptions, 0x80);
    FC4_OFFSET(CShaderHandlerManagerBase, m_PartCreationTimeThisFrame, 0x100);
    FC4_SIZE(CShaderHandlerManagerBase::CShaderInfo, 0x18);
};
