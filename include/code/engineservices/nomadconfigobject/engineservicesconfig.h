// The engine services' settings: crash reports, statistics and the build's version. The PC build has no demo type and
// no statistics user type.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/engineservices/nomadconfigobject/nomadconfigobject.h"

class CCrashHandlerConfig : public CNomadConfigObject {
    DECLARE_NOMAD_OBJECT(CCrashHandlerConfig, CNomadConfigObject)  // line 14

    CCrashHandlerConfig();

private:
    ndStringBase<char> m_PCEngineExecNamePrefix;
    ndStringBase<char> m_PCEditorExecNamePrefix;
    ndStringBase<char> m_PCInGameEditorExecNamePrefix;
    ndStringBase<char> m_symbolPath;
    ndStringBase<char> m_crashListenerPath;
    ndStringBase<char> m_crashReporterPath;
    ndStringBase<char> m_crashServerRepository;
    bool m_IsActive;
    bool m_IsDebug;
};
FC4_SIZE(CCrashHandlerConfig, 0x48);

class CAlternateBloombergServerConfig : public CNomadConfigObject {
    DECLARE_NOMAD_OBJECT(CAlternateBloombergServerConfig, CNomadConfigObject)  // line 52

    CAlternateBloombergServerConfig();

private:
    ndStringBase<char> m_address;
    ndStringBase<char> m_ipRange;
    uint32 m_port;
    ndStringBase<char> m_name;
    uint32 m_reportTypes;
};
FC4_SIZE(CAlternateBloombergServerConfig, 0x30);

class CBloombergConfig : public CNomadConfigObject {
    DECLARE_NOMAD_OBJECT(CBloombergConfig, CNomadConfigObject)  // line 79

    CBloombergConfig();
    CBloombergConfig& operator=(const CBloombergConfig&);  // the original copies the alternate server vector
    __forceinline bool IsFakeVersion() const { return m_fakeVersionEnable; }

private:
    ndStringBase<char> m_serverIP;
    uint32 m_serverPort;
    uint32 m_reporterPort;
    uint32 m_binaryServerPort;
    uint32 m_fpsSamplingRateMs;
    float m_fpsAvgPenalization;
    uint32 m_fpsThreshold;
    bool m_statsEnable;
    ndStringBase<char> m_DefaultDepotPath;
    bool m_fakeVersionEnable;
    ndStringBase<char> m_fakeVersionStamp;
    ndVector<CAlternateBloombergServerConfig> m_alternateServerConfigs;
};
FC4_SIZE(CBloombergConfig, 0x58);

enum ESpecialVersionType {
    ESpecialVersionType_Main,
    ESpecialVersionType_ClosedBeta,
    ESpecialVersionType_CoopTrial,
    ESpecialVersionType_Count,
};

class CEngineServicesConfig : public CNomadConfigObject {
    DECLARE_NOMAD_OBJECT(CEngineServicesConfig, CNomadConfigObject)  // line 226

    FC4_EMIT const char* GetDefaultFilePath() const override {  // line 249
        return "engine\\settings\\DefaultEngineServicesConfig.xml";
    }
    FC4_EMIT const char* GetOverrideFilePath() const override {  // line 250
        return "engine\\settings\\OverrideEngineServicesConfig.xml";
    }

    bool IsOutOfOrderUpdate() const;
    ndStringBase<char> GetSpecialVersionTypeStr() const;
    void SetSpecialVersionType(const ndStringBase<char>& specialVersionType);

protected:
    CEngineServicesConfig();
    virtual ~CEngineServicesConfig();

private:
    void SetResourceLodString(const char* resourceLod);
    const char* GetResourceLodString() const { return nullptr; }  // line 327
    void ParseEngineBuildVersion();
    void ParseBuildVersion(ndStringBase<char>& fileName);

    CCrashHandlerConfig m_crashHandlerConfig;
    CBloombergConfig m_bloombergConfig;
    ndStringBase<char> m_version;
    ndStringBase<char> m_versionXml;
    ndStringBase<char> m_dataChangelist;
    ndStringBase<char> m_codeChangelist;
    ndStringBase<char> m_soundChangelist;
    ndVector<ndStringBase<char>> m_additionalCodeChangelist;
    ndVector<ndStringBase<char>> m_additionalDataChangelist;
    ndVector<ndStringBase<char>> m_additionalSoundChangelist;
    ndStringBase<char> m_codeDepotPath;
    bool m_versionValidated;
    ndStringBase<char> m_serverNotificationIp;
    uint32 m_specialVersionType;  // an ESpecialVersionType
    bool m_localizationDebugCharacter;
    uint32 m_demoModeMP;
    uint32 m_outOfOrderUpdate;
    uint32 m_resourceLod;
    bool m_bc67Compression;
    bool unk_12D;
};
FC4_SIZE(CEngineServicesConfig, 0x130);
