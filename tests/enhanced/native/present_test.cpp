// enhanced/present on a real Windows: a window, a software device and the swap chains the game would get, with the game's
// two threads. Presents, resizes, goes through the window modes and back, and prints what it got. Exit code: the number of
// failed checks. Built by build.py, without an SDK.
#include "fc4_win32.h"
#include "present/com.h"
#include "present/present.h"
#include "present/reflex.h"
#include "runtime/enhanced.h"
#include "runtime/settings.h"

struct Message {
    HWND window;
    unsigned int message;
    uint64 wParam;
    long long lParam;
    uint32 time;
    POINT point;
};
struct WindowClass {
    unsigned int style;
    long long (*procedure)(HWND, unsigned int, uint64, long long);
    int classExtra, windowExtra;
    void *instance, *icon, *cursor, *background;
    const char *menu, *name;
};
FC4_WINAPI unsigned short RegisterClassA(const WindowClass* type);
FC4_WINAPI HWND CreateWindowExA(uint32 exStyle, const char* type, const char* title, uint32 style, int x, int y, int width,
                                int height, HWND parent, void* menu, void* instance, void* parameter);
FC4_WINAPI long long DefWindowProcA(HWND, unsigned int, uint64, long long);
FC4_WINAPI int PeekMessageA(Message* message, HWND window, unsigned int first, unsigned int last, unsigned int remove);
FC4_WINAPI int TranslateMessage(const Message* message);
FC4_WINAPI long long DispatchMessageA(const Message* message);
FC4_WINAPI int SetForegroundWindow(HWND window);
FC4_WINAPI HWND GetForegroundWindow();
FC4_WINAPI int GetWindowRect(HWND window, RECT* rect);
FC4_WINAPI void* GetStdHandle(uint32 which);
FC4_WINAPI int WriteFile(void* file, const void* data, uint32 size, uint32* written, void* overlapped);
FC4_WINAPI void ExitProcess(unsigned int code);
FC4_WINAPI void Sleep(uint32 milliseconds);
FC4_WINAPI uint32 GetTickCount();
FC4_WINAPI void* CreateThread(void* security, uint64 stack, uint32 (*start)(void*), void* parameter, uint32 flags, uint32* id);
FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);
FC4_WINAPI int wsprintfA(char* out, const char* format, ...);

extern "C" int _fltused = 0;
extern "C" void* memset(void* to, int value, uint64 size) {
    for (volatile char* p = static_cast<volatile char*>(to); size--;)
        *p++ = char(value);
    return to;
}
extern "C" void* memcpy(void* to, const void* from, uint64 size) {
    volatile char* p = static_cast<volatile char*>(to);
    for (const char* q = static_cast<const char*>(from); size--;)
        *p++ = *q++;
    return to;
}

EnhancedSettings g_settings = {
#define X(type, name, initial, lowest, highest, text) initial,
    ENHANCED_SETTINGS(X)
#undef X
};

void EnhancedLog(const char* text) {
    uint32 written;
    WriteFile(GetStdHandle(-11), text, uint32(strlen(text)), &written, nullptr);
    WriteFile(GetStdHandle(-11), "\r\n", 2, &written, nullptr);
}
template <class... Arguments> static void Print(const char* format, Arguments... arguments) {
    char line[512];
    wsprintfA(line, format, arguments...);
    EnhancedLog(line);
}
void EnhancedLog(const char* text, uint64 value) { Print("%s %u (%08X)", text, unsigned(value), unsigned(value)); }

static int s_failures;
static bool s_isWine;  // its Direct3D 11 swap chains can't be waited on
static void Check(bool passed, const char* what) {
    Print("%s: %s", passed ? "ok  " : "FAIL", what);
    if (!passed)
        ++s_failures;
}

// --- the render thread, with what renderdeviced3d11.cpp does around a present
static IDXGIFactory* s_factory;
static ID3D11Device* s_device;
static ID3D11DeviceContext* s_context;
static HWND s_window;
static IDXGISwapChain* s_swapChain;
static unsigned int volatile s_width = 640, s_height = 480;
static unsigned int volatile s_bufferWidth, s_bufferHeight, s_frames, s_presentErrors, s_resizes, s_replacements, s_latency;
static bool volatile s_stop, s_stopped, s_flips;

static void Describe() {
    DXGI_SWAP_CHAIN_DESC desc;
    s_swapChain->GetDesc(&desc);
    s_bufferWidth = desc.BufferDesc.Width;
    s_bufferHeight = desc.BufferDesc.Height;
    s_flips = desc.SwapEffect >= DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    IUnknown* swapChain2 = nullptr;
    unsigned int latency = 0;
    if (desc.Flags & kChainWaitable && s_swapChain->QueryInterface(kDXGISwapChain2, reinterpret_cast<void**>(&swapChain2)) >= 0) {
        ComCall<Slot::SwapChain2_GetMaximumFrameLatency, HRESULT>(swapChain2, &latency);
        swapChain2->Release();
    }
    s_latency = latency;
}

static bool Make() {
    DXGI_SWAP_CHAIN_DESC desc = {};
    desc.BufferDesc.Width = s_width;
    desc.BufferDesc.Height = s_height;
    desc.BufferDesc.RefreshRate.Numerator = 60;
    desc.BufferDesc.RefreshRate.Denominator = 1;
    desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT | DXGI_USAGE_BACK_BUFFER;
    desc.BufferCount = 1;
    desc.OutputWindow = s_window;
    desc.Windowed = 1;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    if (PresentCreateSwapChain(s_factory, s_device, desc, true, &s_swapChain) < 0)
        return false;
    Describe();
    return true;
}

static uint32 Render(void*) {
    while (!s_stop) {
        PresentWaitOnRenderThread();
        ID3D11Texture2D* buffer = nullptr;
        ID3D11RenderTargetView* view = nullptr;
        if (s_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&buffer)) >= 0) {
            if (s_device->CreateRenderTargetView(buffer, nullptr, &view) >= 0) {
                const float color[4] = {(s_frames & 63) / 63.0f, 0.2f, 0.4f, 1.0f};
                s_context->ClearRenderTargetView(view, color);
                view->Release();
            }
            buffer->Release();
        }
        const HRESULT result = PresentFrame(s_swapChain, true);
        ++s_frames;
        if (result < 0)
            ++s_presentErrors;
        if (PresentBeginReplace()) {
            s_context->ClearState();
            s_swapChain->Release();
            s_swapChain = nullptr;
            s_context->Flush();
            const bool made = Make();
            PresentEndReplace();
            ++s_replacements;
            if (!made) {
                Check(false, "a new swap chain for the other mode");
                break;
            }
            PresentWindowApply();
        } else if (PresentTakeStale() || s_bufferWidth != s_width || s_bufferHeight != s_height) {
            DXGI_SWAP_CHAIN_DESC desc;
            s_swapChain->GetDesc(&desc);
            s_context->ClearState();
            const HRESULT resized = s_swapChain->ResizeBuffers(desc.BufferCount, s_width, s_height, DXGI_FORMAT_UNKNOWN, desc.Flags);
            if (resized < 0)
                EnhancedLog("ResizeBuffers:", unsigned(resized));
            ++s_resizes;
            Describe();
        }
    }
    s_stopped = true;
    return 0;
}

// --- the engine thread, which has the window
static void Pump() {
    Message message;
    while (PeekMessageA(&message, nullptr, 0, 0, 1)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

// Runs frames until `frames` more are presented; false after ten seconds.
static bool Run(unsigned int frames) {
    const unsigned int until = s_frames + frames;
    for (const uint32 start = GetTickCount(); s_frames < until;) {
        EnhancedWaitForPresent();
        Pump();
        Sleep(1);
        if (GetTickCount() - start > 10000)
            return false;
    }
    return true;
}

static PresentMode s_mode = {false, false, true, 640, 480};
static void SetMode(bool exclusive, bool borderless, unsigned int width, unsigned int height) {
    s_mode.exclusive = exclusive;
    s_mode.borderless = borderless;
    s_mode.width = s_width = width;
    s_mode.height = s_height = height;
    PresentSetMode(s_mode);
}
static void Toggle() { SetMode(!s_mode.exclusive, s_mode.borderless, s_mode.width, s_mode.height); }

static uint32 Watchdog(void*) {
    Sleep(90000);
    EnhancedLog("FAIL: still running after 90 s, some thread hangs");
    ExitProcess(99);
    return 0;
}

static void CheckSizes(const char* name, bool wholeMonitor) {
    MONITORINFO monitor;
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoA(MonitorFromWindow(s_window, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT client, window;
    GetClientRect(s_window, &client);
    GetWindowRect(s_window, &window);
    Print("%s: buffers %u x %u, client area %d x %d, window at %d, %d, monitor %d x %d", name, s_bufferWidth, s_bufferHeight,
          client.right, client.bottom, window.left, window.top, monitor.rcMonitor.right - monitor.rcMonitor.left,
          monitor.rcMonitor.bottom - monitor.rcMonitor.top);
    Check(s_bufferWidth == s_width && s_bufferHeight == s_height, "the buffers have the size asked for");
    if (wholeMonitor)
        Check(window.left == monitor.rcMonitor.left && window.top == monitor.rcMonitor.top &&
                  window.right == monitor.rcMonitor.right && window.bottom == monitor.rcMonitor.bottom,
              "the window covers its monitor");
    else if (long(s_width) + 40 < monitor.rcWork.right - monitor.rcWork.left &&
             long(s_height) + 80 < monitor.rcWork.bottom - monitor.rcWork.top)
        Check(client.right == long(s_width) && client.bottom == long(s_height), "no scaling: the client area is the picture's size");
}

extern "C" void Main() {
    CreateThread(nullptr, 0, Watchdog, nullptr, 0, nullptr);
    s_isWine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
    PresentSetDpiAwareness();
    WindowClass type = {};
    type.procedure = DefWindowProcA;
    type.name = "PresentTest";
    RegisterClassA(&type);
    s_window = CreateWindowExA(0, type.name, "present", 0x00CF0000 | WS_VISIBLE, 0, 0, 640, 480, nullptr, nullptr, nullptr, nullptr);
    Check(s_window != nullptr, "a window");
    SetForegroundWindow(s_window);
    Pump();

    Check(PresentCreateFactory(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&s_factory)) >= 0, "a DXGI factory");
    // The software adapter, taken from the factory as the game takes its first one
    IDXGIAdapter *adapter = nullptr, *software = nullptr;
    for (unsigned int i = 0; !software && s_factory->EnumAdapters(i, &adapter) >= 0; ++i) {
        DXGI_ADAPTER_DESC desc;
        adapter->GetDesc(&desc);
        Print("adapter %u: vendor %04X, device %04X", i, desc.VendorId, desc.DeviceId);
        if (desc.VendorId == 0x1414 && desc.DeviceId == 0x8C)
            software = adapter;
    }
    if (!software)  // not Windows
        s_factory->EnumAdapters(0, &software);
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL level;
    const HRESULT made = D3D11CreateDevice(software, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels, 3, D3D11_SDK_VERSION,
                                           &s_device, &level, &s_context);
    Check(made >= 0, "a Direct3D 11 device");
    if (made < 0 || !s_window)
        ExitProcess(100);
    s_factory->MakeWindowAssociation(s_window, 7);
    PresentDeviceCreated(s_device, s_context);
    EnhancedReflexInitialize(s_device);  // must do nothing here
    EnhancedReflexBeginFrame();
    Check(!EnhancedReflexIsOn(), "no Reflex on a software device");

    if (!Make())
        ExitProcess(101);
    PresentAttachWindow(s_window, Toggle);
    PresentSetMode(s_mode);
    CreateThread(nullptr, 0, Render, nullptr, 0, nullptr);

    const uint32 start = GetTickCount();
    Check(Run(200), "200 frames");
    Print("%u ms, frame latency setting %u, flip model %u", unsigned(GetTickCount() - start), s_latency, unsigned(s_flips));
    Check(s_flips, "the flip model");
    Check(s_latency == 1 || s_isWine, "a waitable swap chain with one frame queued");
    CheckSizes("windowed", false);

    const unsigned int sizes[][2] = {{800, 600}, {513, 389}, {720, 480}};
    for (const auto& size : sizes) {
        SetMode(false, false, size[0], size[1]);
        Check(Run(20), "frames after a resize");
        CheckSizes("resized", false);
    }
    g_settings.vsync = 1;
    Check(Run(30), "frames with vsync");
    g_settings.vsync = 0;

    SetMode(false, true, 720, 480);
    Check(Run(20), "borderless frames");
    CheckSizes("borderless", true);

    ShowWindow(s_window, SW_MINIMIZE);
    Check(Run(5), "frames while minimized");
    ShowWindow(s_window, SW_RESTORE);
    Check(Run(20), "frames after that");
    CheckSizes("restored", true);

    SetForegroundWindow(s_window);
    PostMessageA(s_window, 0x104, 0x0D, 1 << 29);  // Alt+Enter
    Check(Run(60), "frames after Alt+Enter");
    // Windows changes the mode in its own time, and the window asks again after a while if one is under way.
    for (int i = 0; i < 300 && PresentWantsExclusive() && !PresentIsExclusive() && GetForegroundWindow() == s_window; ++i) {
        Run(1);
        Sleep(10);
    }
    Print("exclusive full screen: %s", PresentIsExclusive()                  ? "yes"
                                       : !PresentWantsExclusive()             ? "refused by this system"
                                       : GetForegroundWindow() != s_window ? "no, the window isn't in front"
                                                                              : "no");
    Check(PresentIsExclusive() || !PresentWantsExclusive() || GetForegroundWindow() != s_window, "full screen is entered or given up");
    CheckSizes("Alt+Enter", PresentIsExclusive() || !PresentWantsExclusive());
    SetMode(false, false, 640, 480);
    Check(Run(60), "frames after leaving it");
    Check(!PresentIsExclusive(), "not in full screen");
    Check(s_latency == 1 || s_isWine, "waitable again");
    CheckSizes("windowed", false);

    s_stop = true;
    for (int i = 0; i < 200 && !s_stopped; ++i) {
        Pump();
        Sleep(10);
    }
    PresentReleased(s_swapChain);
    s_swapChain->Release();
    Print("%u frames, %u presents failed, %u resizes, %u other swap chains", s_frames, s_presentErrors, s_resizes, s_replacements);
    Check(s_presentErrors <= 4, "presents fail only while the mode changes");
    Print("%u checks failed", unsigned(s_failures));
    ExitProcess(s_failures);
}
