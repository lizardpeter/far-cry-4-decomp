// enhanced/hardware on a real computer. Prints what it finds, and with the game's systemdetection64.dll in the current
// folder also what that says. Run in the game's `bin` with the enhanced DLL it asks through the game's own functions too.
#include "fc4_win32.h"
#include "hardware/hardware.h"

FC4_WINAPI void ExitProcess(uint32 code);
FC4_WINAPI void* GetStdHandle(uint32 which);
FC4_WINAPI int WriteFile(void* file, const void* data, uint32 size, uint32* written, void* overlapped);
FC4_WINAPI void* LoadLibraryW(const wchar_t* name);
FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);
FC4_WINAPI uint32 GetTickCount();
FC4_WINAPI int GetSystemMetrics(int index);
extern "C" __declspec(dllimport) int wsprintfA(char* out, const char* format, ...);

// What the game's C runtime has.
extern "C" {
int _fltused;
void* memcpy(void* to, const void* from, size_t size) {
    for (size_t i = 0; i < size; i++)
        static_cast<volatile char*>(to)[i] = static_cast<const char*>(from)[i];
    return to;
}
void* memset(void* to, int value, size_t size) {
    for (size_t i = 0; i < size; i++)
        static_cast<volatile char*>(to)[i] = char(value);
    return to;
}
}
void operator delete(void*) {}

using namespace Gear::SystemDetection;

static int g_failures;
static void Write(const char* text) {
    uint32 written, length = 0;
    while (text[length])
        length++;
    WriteFile(GetStdHandle(0xFFFFFFF5), text, length, &written, nullptr);
}
template <class... A> static void Print(const char* format, A... arguments) {
    char line[1024];
    wsprintfA(line, format, arguments...);
    Write(line);
    Write("\r\n");
}
static void Check(bool ok, const char* what) {
    Print("%s: %s", ok ? "ok  " : "FAIL", what);
    g_failures += !ok;
}
static bool Same(const char* a, const char* b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static uint32 Tell(const char* who, Hardware* hardware) {
    const uint32 start = GetTickCount();
    CPU* cpu = hardware->GetCPU();
    Print("%s: %s, vendor %u, %u MHz, %u threads, %u cores, %u packages, SIMD %u", who, cpu->GetName(), cpu->m_vendor,
          uint32(cpu->m_frequency / 1000000), cpu->m_logicalCount, cpu->m_coreCount, cpu->m_packageCount, cpu->m_simd);
    Print("  memory %u MB", uint32(hardware->GetMemory()->m_total >> 20));
    Print("  network %u, %u Mbit/s", hardware->GetNetwork()->m_isConnected, hardware->GetNetwork()->m_speed / 1000000);
    const OS* os = hardware->GetOS();
    Print("  Windows %u, service pack %u, 64 bits %u, %s", os->m_type, os->m_servicePack, os->m_is64Bit, os->m_country);
    Graphics* graphics = hardware->GetGraphics();
    uint32 width = 0, height = 0;
    graphics->GetDesktopSize(width, height);
    Print("  DirectX %u.%u, %u monitors, desktop %u x %u", graphics->m_directXMajor, graphics->m_directXMinor,
          graphics->GetMonitorCount(), width, height);
    for (uint32 i = 0; DisplayAdapter* a = graphics->GetDisplayAdapter(i); i++) {
        Print("  adapter %u: %s, vendor %x, family %u, %u MB", i, a->GetName(), a->m_vendor, a->m_family, uint32(a->m_memory >> 20));
        for (uint32 k = 0; Output* o = a->GetOutput(k); k++) {
            uint32 count = 0;
            while (o->GetDisplayMode(count))
                count++;
            Print("    output %u: %u modes", k, count);
        }
    }
    return GetTickCount() - start;
}

static bool Has(Output* output, const DisplayMode& mode) {
    const uint32 rate = mode.m_refreshRate > 1 ? mode.m_refreshRate : 60;  // unspecified
    for (uint32 i = 0; const DisplayMode* m = output->GetDisplayMode(i); i++)
        if (m->m_width == mode.m_width && m->m_height == mode.m_height && m->m_refreshRate == rate &&
            m->m_bitsPerPixel == mode.m_bitsPerPixel)
            return true;
    return false;
}

extern "C" void Main() {
    LoadLibraryW(L"dxgi.dll");  // the game has it already
    Hardware* ours = HardwareGet();
    const uint32 time = Tell("ours", ours);
    CPU* cpu = ours->GetCPU();
    Check(cpu->m_coreCount && cpu->m_coreCount <= cpu->m_logicalCount && cpu->m_packageCount, "the processors are counted");
    Check(cpu->m_frequency > 100000000ull && cpu->GetName()[0], "the processor has a frequency and a name");
    Check(ours->GetMemory()->m_total > 256ull << 20, "there is memory");
    DisplayAdapter* adapter = ours->GetGraphics()->GetDisplayAdapter(0);
    Check(adapter && !ours->GetGraphics()->GetDisplayAdapter(1), "one adapter");
    Output* output = adapter->GetOutput(0);
    Check(output && !adapter->GetOutput(1) && output->GetDisplayMode(0), "with display modes");
    bool hasDesktop = false, isFit = false;
    for (uint32 i = 0; const DisplayMode* m = output->GetDisplayMode(i); i++) {
        hasDesktop |= int(m->m_width) == GetSystemMetrics(0) && int(m->m_height) == GetSystemMetrics(1);
        isFit |= m->m_width >= 800 && m->m_bitsPerPixel == 32 && m->m_refreshRate > 1;
    }
    Check(hasDesktop, "the desktop's size among them");
    Check(isFit, "and one that the game takes");
    HardwareForget();
    Check(HardwareGet() == ours && ours->GetGraphics()->GetDisplayAdapter(0)->GetOutput(0)->GetDisplayMode(0), "asked anew");
    Check(!GetModuleHandleW(L"systemdetection64.dll"), "without the game's DLL");

    if (void* dll = LoadLibraryW(L".\\systemdetection64.dll")) {
        Hardware* theirs = reinterpret_cast<Hardware* (*)()>(GetProcAddress(dll, "GetHardwareInstance"))();
        const uint32 theirTime = Tell("theirs", theirs);
        Print("  ours took %u ms, theirs %u ms", time, theirTime);
        const CPU* c = theirs->GetCPU();
        Check(c->m_vendor == cpu->m_vendor && c->m_simd == cpu->m_simd && Same(c->GetName(), cpu->GetName()), "the same processor");
        Check(c->m_frequency == cpu->m_frequency, "the same frequency");
        if (cpu->m_logicalCount < 32)
            Check(c->m_logicalCount == cpu->m_logicalCount, "as many threads");
        // Windows' own count of memory can differ a little from WMI's
        Check(theirs->GetMemory()->m_total >> 24 == ours->GetMemory()->m_total >> 24, "as much memory");
        Check(theirs->GetOS()->m_type == ours->GetOS()->m_type && theirs->GetOS()->m_is64Bit == ours->GetOS()->m_is64Bit &&
                  Same(theirs->GetOS()->m_country, ours->GetOS()->m_country), "the same Windows");
        DisplayAdapter* a = theirs->GetGraphics()->GetDisplayAdapter(0);
        Check(a && a->m_vendor == adapter->m_vendor, "the same maker of the card");
        if (Output* o = a ? a->GetOutput(0) : nullptr) {
            bool all = true;
            for (uint32 i = 0; const DisplayMode* m = o->GetDisplayMode(i); i++)
                all &= Has(output, *m);
            Check(all, "every display mode of theirs is one of ours");
        }
    }
    if (void* game = LoadLibraryW(L".\\FC64.dll")) {  // its own exports, which call CSystemDetectionHelper
        const auto start = reinterpret_cast<void (*)()>(GetProcAddress(game, "FCB_Benchmark_SystemDetectionInit"));
        const auto cores = reinterpret_cast<uint32 (*)()>(GetProcAddress(game, "FCB_Benchmark_GetHwNbCore"));
        const auto stop = reinterpret_cast<void (*)()>(GetProcAddress(game, "FCB_Benchmark_SystemDetectionShutdown"));
        const auto score = reinterpret_cast<float (*)()>(static_cast<char*>(game) + 0xE5400);  // GetGPUScore, of the prototype
        start();
        Check(cores() == cpu->m_coreCount, "the game counts the same cores");
        Print("  the game scores the card %u", uint32(score()));
        stop();
        Print("  it has loaded systemdetection64.dll: %s", GetModuleHandleW(L"systemdetection64.dll") ? "yes" : "no");
    }
    Print("%u checks failed", g_failures);
    ExitProcess(g_failures);
}
