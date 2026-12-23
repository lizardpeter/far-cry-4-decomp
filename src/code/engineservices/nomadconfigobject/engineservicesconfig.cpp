#include "code/engineservices/nomadconfigobject/engineservicesconfig.h"
#include "code/engineservices/nomadobject/containermember.h"
#include "code/engineservices/nomadobject/enummember.h"
#include "code/engineservices/nomadobject/virtualmember.h"

class CNomadPath {
public:
    static __forceinline CNomadPath* GetInstance() { return ms_instance; }

    void* unk_00;
    ndStringBase<char> unk_08;  // the folder version.xml is in

protected:
    FC4_EXTERN_MEMBER CNomadPath* ms_instance;
};
class CTimer {
public:
    static __forceinline CTimer* GetInstance() { return ms_instance; }

    unsigned char unk_00[0x58];
    bool unk_58;
    bool unk_59;

protected:
    FC4_EXTERN_MEMBER CTimer* ms_instance;
};
namespace ndStringUtils {
const ndStringBase<char> printf(const char* format, ...);
}

namespace {
struct SSpecialVersionTypeName {  // our name
    const char* m_name;
    uint32 m_type;
};
const SSpecialVersionTypeName sc_SpecialVersionTypeToString[ESpecialVersionType_Count] = {
    {"main", ESpecialVersionType_Main},
    {"closed_beta", ESpecialVersionType_ClosedBeta},
    {"coop_trial", ESpecialVersionType_CoopTrial},
};
}  // namespace

static __forceinline const char* SpecialVersionTypeToString(uint32 type) {  // our name
    for (const SSpecialVersionTypeName& entry : sc_SpecialVersionTypeToString) {
        if (entry.m_type == type)
            return entry.m_name;
    }
    return nullptr;
}

// A member kept in the config file (our macros).
#define CONFIG_MEMBER(Class, Name, Member) CONFIG_MEMBER_HELP(Class, Name, Member, "")
#define CONFIG_MEMBER_HELP(Class, Name, Member, Help)                                                                  \
    CMemberFactory::Create<GenericTypeHandler>(Name, NOMAD_MEMBER(Class, Member, 19),                                  \
                                               new UiNomadConfigObject(UiNomadConfigObject::eUseInConfig, Help))

// 1800D1E20, 1800CD960  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:13
BEGIN_NOMAD_PROPERTIES(CCrashHandlerConfig)
    CONFIG_MEMBER(CCrashHandlerConfig, "PCInGameEditorExecNamePrefix", m_PCInGameEditorExecNamePrefix);
    CONFIG_MEMBER(CCrashHandlerConfig, "PCEditorExecNamePrefix", m_PCEditorExecNamePrefix);
    CONFIG_MEMBER(CCrashHandlerConfig, "PCEngineExecNamePrefix", m_PCEngineExecNamePrefix);
    CONFIG_MEMBER(CCrashHandlerConfig, "SymbolPath", m_symbolPath);
    CONFIG_MEMBER(CCrashHandlerConfig, "CrashReporterApplicationName", m_crashReporterPath);
    CONFIG_MEMBER(CCrashHandlerConfig, "CrashListenerApplicationName", m_crashListenerPath);
    CONFIG_MEMBER(CCrashHandlerConfig, "CrashServerRepository", m_crashServerRepository);
    CONFIG_MEMBER(CCrashHandlerConfig, "IsActive", m_IsActive);
    CONFIG_MEMBER(CCrashHandlerConfig, "IsDebug", m_IsDebug);
END_NOMAD_PROPERTIES

// 1800D1E40  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:35
CCrashHandlerConfig::CCrashHandlerConfig()
    : m_PCEngineExecNamePrefix("nomad"), m_PCEditorExecNamePrefix("editor"),
      m_PCInGameEditorExecNamePrefix("fc2editor"),
      m_symbolPath("\\\\ubisoft.org\\projects\\FarCry3\\Dump\\CrashDump\\Symbols"),
      m_crashListenerPath("bloomberg.listener.crash.exe"), m_crashReporterPath("bloomberg.reporter.crash.exe"),
      m_crashServerRepository("\\\\ubisoft.org\\projects\\FarCry3\\Dump\\CrashDump\\TemporaryStore"), m_IsActive(true),
      m_IsDebug(false) {}

// 1800D2200, 1800CDBC0  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:41
BEGIN_NOMAD_PROPERTIES(CBloombergConfig)
    CONFIG_MEMBER(CBloombergConfig, "ServerIP", m_serverIP);
    CONFIG_MEMBER(CBloombergConfig, "ServerPort", m_serverPort);
    CONFIG_MEMBER(CBloombergConfig, "ReporterPort", m_reporterPort);
    CONFIG_MEMBER(CBloombergConfig, "BinaryServerPort", m_binaryServerPort);
    CONFIG_MEMBER(CBloombergConfig, "FpsSamplingRateMs", m_fpsSamplingRateMs);
    CONFIG_MEMBER(CBloombergConfig, "FpsAvgPenalization", m_fpsAvgPenalization);
    CONFIG_MEMBER(CBloombergConfig, "FpsThreshold", m_fpsThreshold);
    CONFIG_MEMBER(CBloombergConfig, "StatsEnable", m_statsEnable);
    CONFIG_MEMBER(CBloombergConfig, "DefaultCodeDepotPath", m_DefaultDepotPath);
    UiGenericType* uiWrapper = new UiNomadConfigObject(UiNomadConfigObject::eUseInConfig);
    uiWrapper->SetMemberName("AlternateServerConfig");
    CContainerMemberFactory<GenericContainerHandler, NomadVectorProvider, NoChildTypeHandler, 19, 1>::Create(
        &CBloombergConfig::m_alternateServerConfigs, "AlternateServerConfigs", "AlternateServerConfig",
        "AlternateServerConfig", "", uiWrapper);
END_NOMAD_PROPERTIES

// 1800D2220, 1800CDE90  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:55
BEGIN_NOMAD_PROPERTIES(CAlternateBloombergServerConfig)
    CONFIG_MEMBER(CAlternateBloombergServerConfig, "Name", m_name);
    CONFIG_MEMBER(CAlternateBloombergServerConfig, "Adress", m_address);
    CONFIG_MEMBER(CAlternateBloombergServerConfig, "IPRange", m_ipRange);
    CONFIG_MEMBER(CAlternateBloombergServerConfig, "Port", m_port);
    CONFIG_MEMBER(CAlternateBloombergServerConfig, "ReportTypes", m_reportTypes);
END_NOMAD_PROPERTIES

// 1800D2240  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:69
CAlternateBloombergServerConfig::CAlternateBloombergServerConfig()
    : m_address("10.35.0.27"), m_ipRange("10.35."), m_port(11234), m_name("DefaultAlternate"), m_reportTypes(0xFF) {}

// 1800D23B0  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:83  m_binaryServerPort isn't set.
CBloombergConfig::CBloombergConfig()
    : m_serverIP("bloomberg-fcpc-server.ubisoft.org"), m_serverPort(11250), m_reporterPort(11252),
      m_fpsSamplingRateMs(3000), m_fpsAvgPenalization(0.75f), m_fpsThreshold(30), m_statsEnable(false),
      m_DefaultDepotPath("//fcc-branches/fcc-pc"), m_fakeVersionEnable(false) {}

// 1800DB500, 1800D6DD0  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:93
BEGIN_NOMAD_PROPERTIES(CEngineServicesConfig)
    CONFIG_MEMBER(CEngineServicesConfig, "CrashHandlerConfig", m_crashHandlerConfig);
    CONFIG_MEMBER(CEngineServicesConfig, "BloombergConfig", m_bloombergConfig);
    CMemberFactory::Create<BasicTypeHandlerEnum>("selSpecialVersionType",
                                                 NOMAD_MEMBER(CEngineServicesConfig, m_specialVersionType, 3), nullptr);
    CEnumMember* specialVersionTypes = CEnumMember::Create("enumSpecialVersionType");
    for (uint32 i = 0; i < ESpecialVersionType_Count; i++)
        specialVersionTypes->AddValue(SpecialVersionTypeToString(i), i);
    CONFIG_MEMBER(CEngineServicesConfig, "ServerNotificationIp", m_serverNotificationIp);
    CONFIG_MEMBER_HELP(CEngineServicesConfig, "OutOfOrderUpdate", m_outOfOrderUpdate, "OutOfOrder update");
    CVirtualMemberFactory<GenericTypeHandler, 1>::Create(
        "ResourceLod", &CEngineServicesConfig::SetResourceLodString, &CEngineServicesConfig::GetResourceLodString,
        new UiNomadConfigObject(UiNomadConfigObject::eUseInConfig));
    CONFIG_MEMBER(CEngineServicesConfig, "BC67Compression", m_bc67Compression);
END_NOMAD_PROPERTIES

// 1800DC050  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:153
CEngineServicesConfig::CEngineServicesConfig()
    : m_versionValidated(false), m_specialVersionType(ESpecialVersionType_Main), m_localizationDebugCharacter(true),
      m_demoModeMP(0), m_outOfOrderUpdate(0), m_resourceLod(2), m_bc67Compression(false), unk_12D(false) {
    LoadDefault();
    ParseEngineBuildVersion();
}

// 1800D25C0  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:171
void CEngineServicesConfig::SetResourceLodString(const char* resourceLod) {
    if (!resourceLod)
        return;
    ndStringBase<char> name(resourceLod);
    name.m_container.ToUpper();
    if (name == "LOD_SD")
        m_resourceLod = 1;
    else if (name == "LOD_HD")
        m_resourceLod = 2;
    else if (name == "LOD_ALL")
        m_resourceLod = 3;
}

// 1800DB520  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:202
void CEngineServicesConfig::ParseEngineBuildVersion() {
    ndStringBase<char> fileName = ndStringUtils::printf("%s\\%s", CNomadPath::GetInstance()->unk_08.c_str(), "version.xml");
    ParseBuildVersion(fileName);
}

// 1800BB8F0  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:354
bool CEngineServicesConfig::IsOutOfOrderUpdate() const {
    return m_outOfOrderUpdate && !CTimer::GetInstance()->unk_58 && !CTimer::GetInstance()->unk_59;
}

// 1800D2990  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:359
ndStringBase<char> CEngineServicesConfig::GetSpecialVersionTypeStr() const {
    return ndStringBase<char>(SpecialVersionTypeToString(m_specialVersionType));
}

// 1800C0450  code/engineservices/nomadconfigobject/engineservicesconfig.cpp:369
void CEngineServicesConfig::SetSpecialVersionType(const ndStringBase<char>& specialVersionType) {
    if (specialVersionType.Empty())
        return;
    for (const SSpecialVersionTypeName& entry : sc_SpecialVersionTypeToString) {
        if (_stricmp(entry.m_name, specialVersionType.c_str()) == 0) {
            m_specialVersionType = entry.m_type;
            break;
        }
    }
}
