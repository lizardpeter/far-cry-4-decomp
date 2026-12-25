#include "hardware/hardware.h"
#include "fc4_win32.h"
#include "present/com.h"
#include "runtime/lock.h"
#include "threads/topology.h"

struct AdapterDesc {  // DXGI_ADAPTER_DESC
    wchar_t description[128];
    uint32 vendor, device, subsystem, revision;
    uint64 dedicatedVideoMemory, dedicatedSystemMemory, sharedSystemMemory;
    uint32 luid[2];
};
struct VersionInfo {  // OSVERSIONINFOEXW
    uint32 size, major, minor, build, platform;
    wchar_t text[128];
    unsigned short servicePackMajor, servicePackMinor, suites;
    unsigned char product, reserved;
};
struct MemoryStatus {  // MEMORYSTATUSEX
    uint32 size, load;
    uint64 total, available[6];
};
struct NetworkAdapter {  // the beginning of IP_ADAPTER_ADDRESSES_LH
    uint64 unused0;
    NetworkAdapter* next;
    char unused10[0x54];
    uint32 type;    // 6: Ethernet, 71: Wi-Fi
    uint32 status;  // 1: up
    char unused6C[0x4C];
    uint64 sendSpeed, receiveSpeed;  // bits a second, all ones if unknown
};
static_assert(__builtin_offsetof(NetworkAdapter, type) == 100 && __builtin_offsetof(NetworkAdapter, sendSpeed) == 184, "");

FC4_WINAPI int GetVersionExW(VersionInfo* version);
FC4_WINAPI int GlobalMemoryStatusEx(MemoryStatus* status);
FC4_WINAPI int GetUserGeoID(uint32 kind);
FC4_WINAPI int GetGeoInfoA(int location, uint32 type, char* data, int size, unsigned short language);
FC4_WINAPI int GetSystemMetrics(int index);
FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);
extern "C" __declspec(dllimport) long RegGetValueA(void* key, const char* path, const char* value, uint32 flags, uint32* type,
                                                   void* data, uint32* size);
extern "C" __declspec(dllimport) uint32 GetAdaptersAddresses(uint32 family, uint32 flags, void* reserved,
                                                             NetworkAdapter* adapters, uint32* size);

using namespace Gear::SystemDetection;

namespace {

enum { kFactory_EnumAdapters = 7, kAdapter_EnumOutputs = 7, kAdapter_GetDesc = 8 };  // slots
constexpr GUID kDXGIFactory1 = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};

class OurCPU : public CPU {
public:
    const char* GetName() const override { return m_name; }

    void Read() {
        // __cpuid: the vendor, the features and the name
        uint32 r[4];
        const auto cpuid = [&](uint32 leaf) {
            __asm__("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0));
        };
        cpuid(0);
        m_vendor = r[1] == 0x756E6547 ? Vendor_Intel : r[1] == 0x68747541 ? Vendor_AMD : Vendor_Unknown;  // "Genu", "Auth"
        cpuid(1);
        const auto has = [](uint32 bits, int bit) { return (bits >> bit & 1) != 0; };
        m_simd = has(r[2], 20) ? 8 : has(r[2], 19) ? 7 : has(r[2], 9) ? 6 : has(r[2], 0) ? 5 : 4;  // x64 has SSE2
        cpuid(0x80000000);
        m_name[0] = 0;
        if (r[0] >= 0x80000004) {
            for (uint32 i = 0; i < 3; i++) {
                cpuid(0x80000002 + i);
                memcpy(m_name + 16 * i, r, 16);
            }
        }
        m_name[48] = 0;

        uint32 megahertz = 0, size = sizeof(megahertz);
        RegGetValueA(reinterpret_cast<void*>(-0x7FFFFFFELL) /* HKEY_LOCAL_MACHINE */,
                     "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz", 0x10 /* a DWORD */, nullptr, &megahertz, &size);
        m_frequency = uint64(megahertz) * 1000000;

        Topology topology;
        ReadTopology(topology);
        m_logicalCount = topology.logicalCount;
        m_coreCount = topology.coreCount;
        m_packageCount = topology.packageCount;
    }

private:
    char m_name[49];
};

class OurOutput : public Output {
public:
    enum { kMaxModes = 1024 };
    DisplayMode* GetDisplayMode(uint32 index) override { return index < m_count ? &m_modes[index] : nullptr; }

    void Clear() { m_count = 0; }
    bool IsEmpty() const { return !m_count; }
    void Add(uint32 width, uint32 height, uint32 hertz) {
        if (hertz <= 1)  // "unspecified" and "the hardware's default", from virtual displays. The game refuses such modes
            hertz = 60;
        for (uint32 i = 0; i < m_count; i++)  // DXGI lists each once for every way of scaling it
            if (m_modes[i].m_width == width && m_modes[i].m_height == height && m_modes[i].m_refreshRate == hertz)
                return;
        if (m_count == kMaxModes)
            return;
        DisplayMode& mode = m_modes[m_count++];
        mode.m_width = width;
        mode.m_height = height;
        mode.m_bitsPerPixel = 32;
        mode.m_refreshRate = hertz;
    }

private:
    uint32 m_count;
    DisplayMode m_modes[kMaxModes];
};

class OurAdapter : public DisplayAdapter {
public:
    const char* GetName() const override { return m_name; }
    void* GetUnknown10(uint32) override { return nullptr; }
    Output* GetOutput(uint32 index) override { return index ? nullptr : &m_output; }

    OurOutput m_output;
    char m_name[128];
};

void AddModes(OurOutput& output, void* dxgiOutput) {
    uint32 count = 0;
    const auto list = [&](DXGI_MODE_DESC* modes) {  // progressive ones, unstretched: flags 0
        return ComCall<Slot::Output_GetDisplayModeList, HRESULT>(dxgiOutput, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, &count, modes);
    };
    if (list(nullptr) < 0 || !count)
        return;
    auto* modes = static_cast<DXGI_MODE_DESC*>(
        VirtualAlloc(nullptr, count * sizeof(DXGI_MODE_DESC), kMemCommit | kMemReserve, kPageReadWrite));
    if (!modes)
        return;
    if (list(modes) >= 0) {
        for (uint32 i = 0; i < count; i++) {
            const DXGI_RATIONAL rate = modes[i].RefreshRate;
            output.Add(modes[i].Width, modes[i].Height,
                       rate.Denominator ? uint32((uint64(rate.Numerator) + rate.Denominator / 2) / rate.Denominator) : 0);
        }
    }
    VirtualFree(modes, 0, 0x8000 /* MEM_RELEASE */);
}

class OurGraphics : public Graphics {
public:
    DisplayAdapter* GetDisplayAdapter(uint32 index) override { return index ? nullptr : &m_adapter; }
    uint32 GetMonitorCount() const override { return GetSystemMetrics(80 /* SM_CMONITORS */); }
    void GetDesktopSize(uint32& width, uint32& height) const override {
        width = GetSystemMetrics(0);
        height = GetSystemMetrics(1);
    }

    // The first adapter is the one that the game draws with. On a computer with two GPUs the monitor can be the other's, so
    // the modes are those of the first adapter that has a monitor.
    void Read() {
        m_directXMajor = 11;  // the game doesn't run with less
        m_directXMinor = 0;
        m_directXLetter = ' ';
        m_adapter.m_api = 4;  // what the DLL says of DXGI
        m_adapter.m_vendor = m_adapter.m_family = m_adapter.m_model = 0;
        m_adapter.m_memory = 0;
        m_adapter.m_name[0] = 0;
        m_adapter.m_output.Clear();

        void* factory = nullptr;
        using Create = HRESULT(const GUID& iid, void** factory);
        if (Create* create = reinterpret_cast<Create*>(GetProcAddress(GetModuleHandleW(L"dxgi.dll"), "CreateDXGIFactory1")))
            create(kDXGIFactory1, &factory);
        void* adapter = nullptr;
        for (uint32 i = 0; factory && ComCall<kFactory_EnumAdapters, HRESULT>(factory, i, &adapter) >= 0; i++) {
            AdapterDesc desc;
            if (i == 0 && ComCall<kAdapter_GetDesc, HRESULT>(adapter, &desc) >= 0) {
                m_adapter.m_vendor = desc.vendor;
                m_adapter.m_memory = desc.dedicatedVideoMemory;
                uint32 n = 0;
                for (; n < 127 && desc.description[n]; n++)
                    m_adapter.m_name[n] = desc.description[n] < 0x80 ? char(desc.description[n]) : '?';
                m_adapter.m_name[n] = 0;
            }
            void* output = nullptr;
            for (uint32 k = 0; m_adapter.m_output.IsEmpty() &&
                               ComCall<kAdapter_EnumOutputs, HRESULT>(adapter, k, &output) >= 0; k++) {
                AddModes(m_adapter.m_output, output);
                static_cast<IUnknown*>(output)->Release();
            }
            static_cast<IUnknown*>(adapter)->Release();
        }
        if (factory)
            static_cast<IUnknown*>(factory)->Release();

        // Remote desktops and virtual monitors have no list. The game would end with "Could not find suitable display
        // settings!", but the desktop is a mode that works, in a window or borderless.
        if (m_adapter.m_output.IsEmpty()) {
            DEVMODEA now = {};
            now.dmSize = sizeof(now);
            uint32 width, height;
            GetDesktopSize(width, height);
            const bool known = EnumDisplaySettingsA(nullptr, uint32(-1) /* the current ones */, &now) != 0;
            m_adapter.m_output.Add(width, height, known ? now.dmDisplayFrequency : 0);
        }
    }

private:
    OurAdapter m_adapter;
};

void ReadMemory(Memory& memory) {
    MemoryStatus status = {};
    status.size = sizeof(status);
    GlobalMemoryStatusEx(&status);
    memory = {0, status.total, 0};
}

void ReadNetwork(Network& network) {
    network = {false, 0};
    uint32 size = 0;
    enum { kFlags = 1 | 2 | 4 | 8 };  // no addresses, no DNS servers
    GetAdaptersAddresses(0, kFlags, nullptr, nullptr, &size);
    auto* adapters = size ? static_cast<NetworkAdapter*>(VirtualAlloc(nullptr, size, kMemCommit | kMemReserve, kPageReadWrite))
                          : nullptr;
    if (!adapters)
        return;
    if (GetAdaptersAddresses(0, kFlags, nullptr, adapters, &size) == 0) {
        for (NetworkAdapter* a = adapters; a; a = a->next) {
            if ((a->type != 6 && a->type != 71) || a->status != 1)
                continue;
            const uint64 speed = a->sendSpeed == ~0ull ? 0 : a->sendSpeed;
            network.m_isConnected = true;
            const uint32 clamped = speed > 0xFFFFFFFF ? 0xFFFFFFFF : uint32(speed);
            if (clamped > network.m_speed)
                network.m_speed = clamped;
        }
    }
    VirtualFree(adapters, 0, 0x8000 /* MEM_RELEASE */);
}

void ReadOS(OS& os) {
    memset(&os, 0, sizeof(os));
    VersionInfo version = {};
    version.size = sizeof(version);
    if (GetVersionExW(&version)) {
        const bool workstation = version.product == 1;
        if (version.major == 6 && version.minor < 2)  // the game has no names for later ones
            os.m_type = (workstation ? 6 : 0x66) + version.minor;
        os.m_servicePack = version.servicePackMajor;
    }
    os.m_is64Bit = true;
    if (!GetGeoInfoA(GetUserGeoID(16 /* a nation */), 4 /* ISO 3166, 2 letters */, os.m_country, sizeof(os.m_country), 0))
        os.m_country[0] = 0;
}

class OurHardware : public Hardware {
public:
    CPU* GetCPU() override {
        if (Start(kCPU))
            m_cpu.Read();
        return Finish(&m_cpu);
    }
    void* GetLogicalDisks() override { return nullptr; }
    Memory* GetMemory() override {
        if (Start(kMemory))
            ReadMemory(m_memory);
        return Finish(&m_memory);
    }
    Network* GetNetwork() override {
        if (Start(kNetwork))
            ReadNetwork(m_network);
        return Finish(&m_network);
    }
    OS* GetOS() override {
        if (Start(kOS))
            ReadOS(m_os);
        return Finish(&m_os);
    }
    Graphics* GetGraphics() override {
        if (Start(kGraphics))
            m_graphics.Read();
        return Finish(&m_graphics);
    }
    void* GetUnknown38() override { return nullptr; }

    void Forget() {
        Lock lock(m_lock);
        m_known = 0;
    }

private:
    enum Part : uint32 { kCPU = 1, kMemory = 2, kNetwork = 4, kOS = 8, kGraphics = 16 };
    bool Start(Part part) {
        AcquireSRWLockExclusive(&m_lock);
        const bool read = !(m_known & part);
        m_known |= part;
        return read;
    }
    template <class T> T* Finish(T* part) {
        ReleaseSRWLockExclusive(&m_lock);
        return part;
    }

    SRWLOCK m_lock = {};
    uint32 m_known = 0;
    OurCPU m_cpu;
    Memory m_memory;
    Network m_network;
    OS m_os;
    OurGraphics m_graphics;
};

}  // namespace

struct InPlace {};
__forceinline void* operator new(size_t, InPlace, void* memory) { return memory; }

// Made at the first use, because this DLL has no C runtime that would run constructors.
static SRWLOCK s_making;
static OurHardware* s_hardware;
alignas(16) static char s_memory[sizeof(OurHardware)];

Hardware* HardwareGet() {
    Lock lock(s_making);
    if (!s_hardware)
        s_hardware = new (InPlace(), s_memory) OurHardware;
    return s_hardware;
}

void HardwareForget() { static_cast<OurHardware*>(HardwareGet())->Forget(); }

float HardwareScoreGpu(uint64 dedicatedMemory) {
    const uint32 megabytes = uint32(dedicatedMemory >> 20);  // a card sold with 3 GB has a little less
    return megabytes >= 2900 ? 5.0f : megabytes >= 1800 ? 4.0f : megabytes >= 900 ? 3.0f : megabytes >= 450 ? 2.0f : 1.0f;
}
