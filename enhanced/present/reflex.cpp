#include "present/reflex.h"
#include "fc4_win32.h"
#include "runtime/enhanced.h"
#include "runtime/settings.h"

FC4_WINAPI void* LoadLibraryExW(const wchar_t* name, void* reserved, uint32 flags);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);

// nvapi.h's structures (R530 and later; the same sizes since the first)
struct NvSleepMode {
    unsigned int version;
    bool lowLatencyMode, lowLatencyBoost;
    unsigned int minimumIntervalUs;
    bool useMarkersToOptimize, useMinQueueTime;
    unsigned char reserved[30];
};
FC4_SIZE(NvSleepMode, 44);
struct NvLatencyMarker {
    unsigned int version;
    uint64 frame;
    int marker;
    uint64 reserved0;
    unsigned char reserved[56];
};
FC4_SIZE(NvLatencyMarker, 88);
template <class T> static constexpr unsigned int VersionOf() { return sizeof(T) | 1 << 16; }

static ID3D11Device* s_device;
static int (*s_setSleepMode)(ID3D11Device*, NvSleepMode*);
static int (*s_sleep)(ID3D11Device*);
static int (*s_setMarker)(ID3D11Device*, NvLatencyMarker*);
static ReflexDriver s_driver;
static bool s_isOn, s_hasBegun;
static uint64 s_simulationFrame, s_renderFrame;  // 0: none yet

static int SetMode(bool on, bool boost) {
    NvSleepMode mode = {};
    mode.version = VersionOf<NvSleepMode>();
    mode.lowLatencyMode = on;
    mode.lowLatencyBoost = boost;
    mode.useMarkersToOptimize = true;
    return s_setSleepMode(s_device, &mode);
}

static void Sleep() { s_sleep(s_device); }

static void SetMarker(EReflexMarker marker, uint64 frame) {
    NvLatencyMarker parameters = {};
    parameters.version = VersionOf<NvLatencyMarker>();
    parameters.frame = frame;
    parameters.marker = marker;
    s_setMarker(s_device, &parameters);
}

void EnhancedReflexInitialize(const ReflexDriver& driver) {
    if (g_settings.reflex)
        s_driver = driver;
}

void EnhancedReflexInitialize(ID3D11Device* device) {
    if (!g_settings.reflex)
        return;
    void* nvapi = LoadLibraryExW(L"nvapi64.dll", nullptr, 0x800 /* only from the system's folder */);
    using Query = void*(unsigned int id);
    Query* query = nvapi ? reinterpret_cast<Query*>(GetProcAddress(nvapi, "nvapi_QueryInterface")) : nullptr;
    if (!query)
        return EnhancedLog("Reflex: no NVIDIA driver");
    int (*initialize)() = reinterpret_cast<int (*)()>(query(0x0150E828));
    s_setSleepMode = reinterpret_cast<int (*)(ID3D11Device*, NvSleepMode*)>(query(0xAC1CA9E0));
    s_sleep = reinterpret_cast<int (*)(ID3D11Device*)>(query(0x852CD1D2));
    s_setMarker = reinterpret_cast<int (*)(ID3D11Device*, NvLatencyMarker*)>(query(0xD9984C05));
    if (!initialize || !s_setSleepMode || !s_sleep || !s_setMarker || initialize() != 0)
        return EnhancedLog("Reflex: the NVIDIA driver is too old");
    s_device = device;
    s_driver = {SetMode, Sleep, SetMarker};
}

static void Mark(EReflexMarker marker, uint64 frame) {
    if (s_isOn && frame)
        s_driver.mark(marker, frame);
}

void EnhancedReflexBeginFrame() {
    if (!s_driver.sleep)
        return;
    if (!s_hasBegun) {
        s_hasBegun = true;
        const bool boost = g_settings.reflex == 2;
        const int status = s_driver.setMode(true, boost);
        s_isOn = status == 0;
        if (s_isOn)
            EnhancedLog(boost ? "Reflex: on, with boost" : "Reflex: on");
        else
            EnhancedLog("Reflex: refused for this GPU:", unsigned(status));
    }
    if (!s_isOn)
        return;
    s_driver.sleep();
    ++s_simulationFrame;
    Mark(kReflexSimulationStart, s_simulationFrame);
}

void EnhancedReflexHandOver() {
    Mark(kReflexSimulationEnd, s_simulationFrame);
    s_renderFrame = s_simulationFrame;
}

void EnhancedReflexMarker(EReflexMarker marker) {
    const bool isRender = marker >= kReflexRenderSubmitStart && marker <= kReflexPresentEnd;
    Mark(marker, isRender ? s_renderFrame : s_simulationFrame);
}

bool EnhancedReflexIsOn() { return s_isOn; }

unsigned long long EnhancedReflexRenderFrame() { return s_isOn ? s_renderFrame : 0; }
