#include "present/present.h"
#include "fc4_win32.h"
#include "present/com.h"
#include "runtime/enhanced.h"
#include "runtime/settings.h"

FC4_WINAPI void* GetModuleHandleW(const wchar_t* name);
FC4_WINAPI void* GetProcAddress(void* module, const char* name);

// One buffer on the screen, one queued, one being drawn. More than two adds no latency, since the queue is waited on.
static const unsigned int kBuffers = 3;

static IDXGISwapChain* s_chain;  // the main one; the device owns it
static unsigned int s_chainFlags;
static bool s_chainFlips, s_waitableRefused;
static long volatile s_chainLock, s_stale;

// The frames presented on the main chain, and how many of them have been waited for.
static long volatile s_presented, s_waitedFor;

// The main chain's waitable object: a semaphore that is released for each frame the display takes. The render thread
// leaves a new one here, or kNone; the waiting thread takes it over, so that none is closed while it is waited on.
static void* const kNone = reinterpret_cast<void*>(-1);
static void* volatile s_newWaitable;
static long volatile s_newWaitableFrom;  // s_presented when it was made
static void* s_waitable;
static bool volatile s_hasWaitable;

// For a chain that can't be waited on: a fence, passed when the GPU has finished a frame. Windows 10 1703.
static IUnknown *s_fence, *s_fenceContext;

HRESULT PresentCreateFactory(const GUID& iid, void** factory) {
    void* dxgi = GetModuleHandleW(L"dxgi.dll");
    using Create2 = HRESULT(unsigned int flags, const GUID& iid, void** factory);
    using Create = HRESULT(const GUID& iid, void** factory);
    if (Create2* create = reinterpret_cast<Create2*>(GetProcAddress(dxgi, "CreateDXGIFactory2")))
        if (create(0, iid, factory) >= 0)
            return 0;
    const char* const names[] = {"CreateDXGIFactory1", "CreateDXGIFactory"};
    for (const char* name : names)
        if (Create* create = reinterpret_cast<Create*>(GetProcAddress(dxgi, name)))
            if (create(iid, factory) >= 0)
                return 0;
    return E_FAIL;
}

void PresentDeviceCreated(ID3D11Device* device, ID3D11DeviceContext* context) {
    IUnknown* dxgiDevice = nullptr;
    if (device->QueryInterface(kDXGIDevice1, reinterpret_cast<void**>(&dxgiDevice)) >= 0) {
        // For every chain without the waitable flag: Present blocks rather than queue a second frame. The default is 3.
        ComCall<Slot::Device1_SetMaximumFrameLatency, HRESULT>(dxgiDevice, 1u);
        dxgiDevice->Release();
    }
    IUnknown* device5 = nullptr;
    if (device->QueryInterface(kD3D11Device5, reinterpret_cast<void**>(&device5)) < 0)
        return;
    IUnknown *fence = nullptr, *context4 = nullptr;
    if (context->QueryInterface(kD3D11DeviceContext4, reinterpret_cast<void**>(&context4)) >= 0) {
        if (ComCall<Slot::Device5_CreateFence, HRESULT>(device5, uint64(s_presented), 0u, &kD3D11Fence, &fence) >= 0) {
            s_fenceContext = context4;
            s_fence = fence;
        } else {
            context4->Release();
        }
    }
    device5->Release();
}

static bool IsTearingSupported(IDXGIFactory* factory) {
    IUnknown* factory5 = nullptr;
    int allowed = 0;
    if (factory->QueryInterface(kDXGIFactory5, reinterpret_cast<void**>(&factory5)) >= 0) {
        if (ComCall<Slot::Factory5_CheckFeatureSupport, HRESULT>(factory5, 0 /* PRESENT_ALLOW_TEARING */, &allowed, 4u) < 0)
            allowed = 0;
        factory5->Release();
    }
    return allowed != 0;
}

static void* TakeWaitable(IDXGISwapChain* swapChain) {
    IUnknown* swapChain2 = nullptr;
    void* waitable = nullptr;
    if (swapChain->QueryInterface(kDXGISwapChain2, reinterpret_cast<void**>(&swapChain2)) >= 0) {
        ComCall<Slot::SwapChain2_SetMaximumFrameLatency, HRESULT>(swapChain2, 1u);
        waitable = ComCall<Slot::SwapChain2_GetFrameLatencyWaitableObject, void*>(swapChain2);
        if (waitable)
            WaitForSingleObject(waitable, 0);  // it starts with one, for an app that waits before its first frame
        swapChain2->Release();
    }
    return waitable;
}

HRESULT PresentCreateSwapChain(IDXGIFactory* factory, ID3D11Device* device, const DXGI_SWAP_CHAIN_DESC& original,
                               bool main, IDXGISwapChain** swapChain) {
    const bool exclusive = main && PresentWantsExclusive();
    const bool tearing = IsTearingSupported(factory);
    bool waitable = main && !exclusive;
    HRESULT result = E_FAIL;
    DXGI_SWAP_CHAIN_DESC desc;
    // The best first. A system refuses a chain with an effect or a flag it doesn't know.
    for (int attempt = 0; attempt < 9 && result < 0; ++attempt) {
        const bool flips = attempt < 8, wantsWaitable = !(attempt & 2), wantsTearing = !(attempt & 1);
        if (flips && ((wantsWaitable && !waitable) || (wantsTearing && !tearing)))
            continue;
        desc = original;
        desc.Windowed = 1;  // full screen is entered later, by the window's thread
        desc.Flags = exclusive ? DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH : 0;
        if (flips) {
            desc.SwapEffect = attempt < 4 ? DXGI_SWAP_EFFECT_FLIP_DISCARD : DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            desc.BufferCount = kBuffers;
            desc.SampleDesc.Count = 1;  // the flip model has no other
            desc.SampleDesc.Quality = 0;
            desc.Flags |= (wantsWaitable ? kChainWaitable : 0) | (wantsTearing ? kChainTearing : 0);
        }
        *swapChain = nullptr;
        result = factory->CreateSwapChain(device, &desc, swapChain);
    }
    if (result < 0) {
        EnhancedLog("no swap chain; CreateSwapChain says", unsigned(result));
        return result;
    }
    if (!main)
        return result;

    void* handle = desc.Flags & kChainWaitable ? TakeWaitable(*swapChain) : nullptr;
    if (waitable && !handle)
        s_waitableRefused = true;
    s_hasWaitable = handle != nullptr;
    s_newWaitableFrom = s_presented;
    void* unused = _InterlockedExchangePointer(&s_newWaitable, handle ? handle : kNone);
    if (unused && unused != kNone)
        CloseHandle(unused);
    s_chainFlags = desc.Flags;
    s_chainFlips = desc.SwapEffect >= DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    s_chain = *swapChain;
    s_stale = 0;
    EnhancedLog(desc.SwapEffect == DXGI_SWAP_EFFECT_FLIP_DISCARD      ? "swap chain: flip model, discard"
                : desc.SwapEffect == DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL ? "swap chain: flip model, sequential"
                                                     : "swap chain: copied by the desktop (no flip model here)");
    EnhancedLog(desc.Flags & kChainTearing ? "  tearing allowed" : "  no tearing in a window");
    EnhancedLog(handle                ? "  frames wait for the display, one queued"
                : s_fence             ? "  frames wait for the GPU, one queued"
                                      : "  Present waits, one queued");
    return result;
}

HRESULT PresentFrame(IDXGISwapChain* swapChain, bool main) {
    const unsigned int interval = g_settings.vsync ? 1 : 0;
    if (!main)
        return swapChain->Present(interval, 0);
    const unsigned int flags = !interval && (s_chainFlags & kChainTearing) && !PresentIsExclusive() ? kPresentTearing : 0;
    if (s_fence && !s_hasWaitable)  // before Present, which sends it off with the frame
        ComCall<Slot::Context4_Signal, HRESULT>(s_fenceContext, s_fence, uint64(s_presented + 1));
    _InterlockedIncrement(&s_presented);  // before Present: the display can be done before it returns
    const HRESULT result = swapChain->Present(interval, flags);
    if (result != 0)  // occluded or failed: nothing was queued
        _InterlockedDecrement(&s_presented);
    if (result == kInvalidCall)
        s_stale = 1;
    return result;
}

// One thread at a time; a second one doesn't wait.
static void Wait() {
    // A display that takes nothing (off, unplugged) must not stop the game: the first time, this long, and then not at all.
    const uint32 kPatience = 250, kQuiet = 34;  // ms
    static bool isLost;    // frames are out that may or may not be reported yet
    static void* passed;  // the fence's event
    static long volatile busy;
    if (_InterlockedExchange(&busy, 1))
        return;
    if (void* fresh = _InterlockedExchangePointer(&s_newWaitable, nullptr)) {
        if (s_waitable)
            CloseHandle(s_waitable);
        s_waitable = fresh == kNone ? nullptr : fresh;
        s_waitedFor = s_newWaitableFrom;
        isLost = false;
    }
    if (s_waitable) {
        // The semaphore is released once for each frame, and has to be taken exactly as often: one release too many left
        // in it would let every later frame begin one frame early.
        if (!isLost) {
            // Only what is out now: a frame that is presented meanwhile is waited for next time.
            const long presented = s_presented;
            while (presented - s_waitedFor > 0 && !isLost) {
                if (WaitForSingleObject(s_waitable, kPatience) == 0)
                    s_waitedFor = s_waitedFor + 1;
                else
                    isLost = true;
            }
        } else if (WaitForSingleObject(s_waitable, 0) == 0) {  // it lives: let everything that is out come in
            for (int i = 0; i < 16 && WaitForSingleObject(s_waitable, kQuiet) == 0; ++i) {
            }
            s_waitedFor = s_presented;
            isLost = false;
        }
        if (isLost)
            s_waitedFor = s_presented;
    } else {
        const long presented = s_presented;
        if (s_fence && presented - s_waitedFor > 0) {
            const uint64 target = uint64(presented);
            if (!passed)
                passed = CreateEventA(nullptr, 0, 0, nullptr);
            if (passed && ComCall<Slot::Fence_GetCompletedValue, uint64>(s_fence) < target &&
                ComCall<Slot::Fence_SetEventOnCompletion, HRESULT>(s_fence, target, passed) >= 0)
                WaitForSingleObject(passed, kPatience);
        }
        s_waitedFor = presented;
    }
    _InterlockedExchange(&busy, 0);
}

static bool volatile s_engineWaits;
static const PresentBackend* s_backend;

void PresentUseBackend(const PresentBackend* backend) { s_backend = backend; }
const PresentBackend* PresentGetBackend() { return s_backend; }

void EnhancedWaitForPresent() {
    if (s_backend)
        return s_backend->wait();
    s_engineWaits = true;
    Wait();
}

void PresentWaitOnRenderThread() {
    // One frame in the display's queue is normal here: the engine thread waited for the one before it.
    if (s_presented - s_waitedFor >= (s_engineWaits ? 2 : 1))
        Wait();
}

bool PresentLimitsQueue() { return s_chain != nullptr && (s_hasWaitable || s_fence); }

bool PresentTakeStale() { return _InterlockedExchange(&s_stale, 0) != 0; }
void PresentMarkStale() { s_stale = 1; }

IDXGISwapChain* PresentLockChain() {
    if (_InterlockedExchange(&s_chainLock, 1))
        return nullptr;
    // Only a chain made for it can go full screen.
    if (s_chain && (PresentIsExclusive() || !(s_chainFlags & kChainWaitable)))
        return s_chain;
    _InterlockedExchange(&s_chainLock, 0);
    return nullptr;
}
void PresentUnlockChain() { _InterlockedExchange(&s_chainLock, 0); }

bool PresentBeginReplace() {
    if (!s_chain || !s_chainFlips || PresentIsExclusive())
        return false;
    const bool isWaitable = (s_chainFlags & kChainWaitable) != 0;
    if (PresentWantsExclusive() ? !isWaitable : isWaitable || s_waitableRefused)
        return false;
    if (_InterlockedExchange(&s_chainLock, 1))
        return false;
    if (PresentIsExclusive()) {  // entered since
        _InterlockedExchange(&s_chainLock, 0);
        return false;
    }
    s_chain = nullptr;
    return true;
}
void PresentEndReplace() { _InterlockedExchange(&s_chainLock, 0); }

void PresentReleased(IDXGISwapChain* swapChain) {
    if (swapChain && swapChain == s_chain) {
        PresentLeaveExclusive();
        s_chain = nullptr;
    }
}
