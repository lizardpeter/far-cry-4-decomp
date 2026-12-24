// Presentation with the least latency Direct3D 11 allows (docs/presentation.md): a flip-model swap chain that is waited
// on before a frame begins, tearing when vsync is off, and window modes that are only ever changed by the window's thread.
#pragma once
#include "external/d3d11/d3d11.h"

// Until the display has taken every frame presented so far. To be called by the engine thread at the start of each frame,
// before any other wait and before the input is read. Returns at once when nothing is queued; gives up after 0.25 s.
void EnhancedWaitForPresent();

// --- The render thread's side. "Main" is the game's own swap chain, slot 0; the editor has others.
HRESULT PresentCreateFactory(const GUID& iid, void** factory);  // the newest DXGI there is
void PresentDeviceCreated(ID3D11Device* device, ID3D11DeviceContext* context);
// A windowed swap chain with `original`'s size, window and format, the best kind this system makes.
HRESULT PresentCreateSwapChain(IDXGIFactory* factory, ID3D11Device* device, const DXGI_SWAP_CHAIN_DESC& original,
                               bool main, IDXGISwapChain** swapChain);
HRESULT PresentFrame(IDXGISwapChain* swapChain, bool main);
// Before a frame is recorded: waits if the engine thread doesn't do it (loading) or got too far ahead.
void PresentWaitOnRenderThread();
bool PresentLimitsQueue();       // the waits above keep the GPU's queue short, nothing else has to
bool PresentTakeStale();         // the buffers must be resized, whatever their size: full screen was entered or left
void PresentMarkStale();
// Exclusive full screen and waiting on the swap chain exclude each other, so a change of mode takes a new swap chain.
// True: the window's thread keeps its hands off the old one, until PresentEndReplace.
bool PresentBeginReplace();
void PresentEndReplace();
void PresentReleased(IDXGISwapChain* swapChain);  // it is about to be: leaves full screen, which it must not die in

// --- Another renderer than Direct3D (enhanced/vulkan). Its device calls nothing in the section above.
struct PresentBackend {
    void (*wait)();  // for EnhancedWaitForPresent
    // On the window's thread. Enter gives the display this size, or its own where it has no such mode, covers it with the
    // window and says whether it did; it is called again for another size.
    bool (*enterFullscreen)(HWND window, unsigned int width, unsigned int height);
    void (*leaveFullscreen)(HWND window);
};
void PresentUseBackend(const PresentBackend* backend);
const PresentBackend* PresentGetBackend();  // null for Direct3D

// --- Window modes
struct PresentMode {
    bool exclusive;
    bool borderless;      // when it isn't exclusive
    bool canChangeStyle;  // the window is ours to restyle and move
    unsigned int width, height;
};
void PresentAttachWindow(HWND window, void (*toggleFullscreen)());  // toggleFullscreen: for Alt+Enter, on the window's thread
void PresentSetMode(const PresentMode& mode);  // any thread; the window's thread does it when it next takes messages
bool PresentWantsExclusive();
bool PresentIsExclusive();
void PresentLeaveExclusive();
// The mode of `output` for this size with the rate nearest to `rate` Hz, or the highest one for 0.
bool PresentPickMode(IDXGIOutput* output, unsigned int width, unsigned int height, unsigned int rate, DXGI_MODE_DESC& mode);
// Windows never scales the picture and reports real pixels. Before the first window is made.
void PresentSetDpiAwareness();

// --- Between present.cpp and window.cpp
IDXGISwapChain* PresentLockChain();  // the main one, or null while there is none or the render thread replaces it
void PresentUnlockChain();
void PresentWindowApply();  // asks the window's thread to look at the mode again
