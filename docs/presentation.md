# Presentation in the enhanced build

From a finished frame to the screen: `enhanced/present/` and what it replaces in the device layer (P0040 to P0047). How the
original does it: [device3d.md](device3d.md), "Swap chains". The threads: [frame-loop.md](frame-loop.md).

| File | |
|---|---|
| `enhanced/present/present.cpp` | makes swap chains, presents, waits |
| `enhanced/present/window.cpp` | window modes, display modes, Alt+Enter, DPI |
| `enhanced/present/devicemode.cpp` | the device's mode, handed to `window.cpp` |
| `enhanced/present/reflex.cpp` | NVIDIA Reflex |
| `enhanced/code/platforms/windows/graphicstoolbox/device3d/renderdeviced3d11.cpp` | the device's functions over these |

The Vulkan renderer uses the window modes, Alt+Enter and Reflex's order of calls too, through `PresentBackend` and
`ReflexDriver`: its own functions to wait, to enter and leave full screen, and to reach the driver
([vulkan.md](vulkan.md)). The rest of this page is about Direct3D.

## The swap chain

`PresentCreateSwapChain` tries, in this order, and writes to `fc4_enhanced.log` what it got:

| Step | Needs |
|---|---|
| `FLIP_DISCARD`, waitable, tearing allowed | Windows 10 |
| the same without tearing, then without waiting, then without either | |
| `FLIP_SEQUENTIAL`, the same four | Windows 8, 8.1 for waiting |
| the original's: `DISCARD`, copied by the desktop | Windows 7 |

Three buffers: one on the screen, one queued, one being drawn. They add no latency, because the queue is waited on. The
flip model has no multisampled buffers, so there is one sample.

`Present` gets interval 1 with `vsync=1` and 0 without, then with `ALLOW_TEARING` in a window. The setting in the ini counts, not
the game's menu, nor the scripts that set an interval.

## Waiting

The waitable object is a semaphore that DXGI releases when the display has taken a frame. With a maximum latency of 1,
`EnhancedWaitForPresent()` returns once every frame presented before the call is on the screen (or, tearing, drawn).

- **Where:** the engine thread, at the start of a frame, before any other wait and before the input is read.
  `WaitForFrameStart` (enhanced/framepacing) is the place: `EnhancedWaitForPresent(); EnhancedReflexBeginFrame();`, then the limiter.
- **How far the threads run apart:** the engine thread simulates N+1 while the render thread records N, as in the
  original. So one frame may be queued behind the one on the screen. Waiting for N as well would save that frame, and
  leave the GPU idle for the whole CPU time of each frame.
- **Counting:** the semaphore is taken exactly as often as frames were presented. A release left over would let every later
  frame begin one frame early, unnoticed. The one it starts with is taken when it is made.
- **A display that takes nothing** (off, unplugged) costs one wait of 0.25 s. After that nothing is waited for until a release comes.
- **Nobody calls it** (loading, or a build without the limiter): the render thread waits itself, before it records
  (`PresentWaitOnRenderThread`, from `CGPUTiming::OnBeginFrame`).
- **Where a chain can't be waited on:** a fence that the GPU passes after each frame (Windows 10 1703), and `Present` that
  blocks at one queued frame (`IDXGIDevice1::SetMaximumFrameLatency(1)`).

`CGPUTiming`'s own limit (`GPUMaxBufferedFrames`), which polls a query, is off while one of these works.

## Window modes

The game's options choose the mode. Everything that touches the window, enters or leaves full screen runs on the window's
own thread, when it takes messages. The render thread only makes chains and resizes buffers, between two frames.

| Mode | |
|---|---|
| Windowed | A client area of exactly the picture's size, in the middle of the monitor the window is on. Afterwards it stays where the player puts it |
| Borderless | Covers the monitor it is on, and follows a change of its mode. Another resolution than the monitor's is stretched |
| Full screen | Exclusive. The size asked for at the rate nearest to `refresh_rate`, or the highest for 0, from DXGI's own list with its exact fractions (143.981 Hz is 143981/1000). No limit on the rate or the list. A size the monitor doesn't have is stretched to its own |

Borderless is as fast as full screen on Windows 10 and later at the monitor's own resolution: Windows then shows the
buffers directly. It also keeps the desktop's refresh rate, so set that to the highest. Direct3D 11 can't wait on a swap
chain in exclusive full screen, so that mode uses the fence.

- Full screen and back takes another swap chain, because of that. The old one is released first, with everything that refers to it.
- Alt+Enter toggles full screen, once. DXGI no longer handles it (`MakeWindowAssociation`).
- Another program in front: full screen is left and the window minimized. It comes back when it is activated.
- If Windows refuses full screen, the game goes on borderless.
- A lost device (driver crash or update) ends the game with a message, and the reason in the log. The engine can't make its
  resources again; the original hung.

DPI awareness (per monitor, version 2 if there is one) is set before the first window. New profiles get the monitor's
own resolution (P0047).

## Reflex

`nvapi64.dll` is loaded from the system's folder if it is there. Nothing is switched on before the first
`EnhancedReflexBeginFrame`, so a build in which nobody calls it has no Reflex.

| Call | Thread | By |
|---|---|---|
| `EnhancedReflexBeginFrame`: sleep, frame number, simulation start | engine, start of frame | the frame limiter (P0031) |
| `EnhancedReflexMarker(kReflexInputSample)` | engine, where the mouse is read | P0020 |
| `EnhancedReflexHandOver`: simulation end | engine, before the render task starts | P0045 |
| submission and present markers | render | P0043, P0044 |

## Tested

- `tests/enhanced/test_present.py`, in the emulator with fake COM objects, windows and display: every step down, the wait's
  counting, buffers released before a resize, the choice of modes, Alt+Enter, focus, refusal, Reflex's calls.
- `tests/enhanced/native/present_test.cpp`, a program around `enhanced/present` with two threads as in the game. Under Wine 9
  all its checks pass, but Wine has no waitable Direct3D 11 swap chain, so there the wait is untested. The `native` job of
  `.github/workflows/enhanced.yml` runs it on Windows.

**Not tested:** the game itself with this, real graphics cards, monitors above 60 Hz, several monitors, Reflex on an
NVIDIA card, Windows 7 to 8.1. Whether something in the game holds the back buffer across a `Flip` is read from the code, not
seen: then `ResizeBuffers` fails, the log says so, and the old size is kept and stretched.
