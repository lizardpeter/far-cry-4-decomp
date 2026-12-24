# The graphics device (PC prototype)

The renderer talks to `Device3D::CRenderDevice` (`include/code/graphicstoolbox/device3d/device3d.h`): 99 virtual
functions, each with its slot in the header. The PC build has one implementation, `CRenderDeviceD3D11`, made by
`Device3D::CreateAndInitialize` (18018ADB0). It adds five virtuals that the renderer needs too: the state cache, the
viewport offset (2) and the compute passes (2).

## What a Vulkan back end has to provide

1. The 99 virtuals, or fewer: 23 only answer yes or no (`Is...`), 14 do nothing on PC (lost-device callbacks, `Suspend`,
   `Resume`, `SetWireframeMode`, stream frequencies, `ResolveDepth(surface, texture)`...). `ResolveDepth` never did
   anything here, so depth is read from the depth texture itself.
2. The five of `CRenderDeviceD3D11`. `SStateCache` holds native pointers and is used directly by `CShaderHandler`,
   `CVertexBuffer`, `CIndexBuffer` and `CVertexDeclaration`; replace it whole.
3. The resource classes, which are not behind the interface: `CTexture`, `CSurface`, `CVertexBuffer`, `CIndexBuffer`,
   `CStructuredBufferTypeless`, `CVertexDeclaration`, `COcclusionQuery`, `CConstantBuffer`, and `CRenderStateCacheNative`.
   They call Direct3D themselves, through `GetD3D11Device` and the two context functions.
4. The shader classes (`CShaderHandler`, `C*ShaderData`), which bind shaders, constants and samplers on the context.
5. A replacement for the places outside the layer, listed below.

### A pass

`_SetRenderTarget`, `_SetDepthStencil`, `_SetViewport`, `_Clear` only record. `_BeginFrame` (18018BE10) starts a pass:

1. the whole context goes back to defaults (`SStateCache::CommitDefaultState`: 23 calls, whatever was bound), but shaders
   and the hull and domain stages;
2. the views of the recorded targets are made if need be, the recorded clear is done, targets and viewport are bound.
   Always five targets, null or not, and five viewports, of which two are the pass's and three are empty.

`_EndFrame` does nothing but clear a flag. This maps to one dynamic rendering scope for each `_BeginFrame`, with the clear as a load
operation; nothing says when a pass ends, so end it at the next `_BeginFrame`, compute pass, copy, resolve or `Flip`.
`_BeginComputeShader` is a pass without targets, then resource views are unbound from the vertex, pixel and geometry
stages; `_EndComputeShader` binds them again from the cache.

Draw calls take primitive counts and set the topology, then `SStateCache::Commit` sends what changed among input
layout, topology, blend, depth-stencil and rasterizer states. Vertex buffers (4 streams), the index buffer (16-bit only) and
resource views are set at once, unless the cache has them.

Conventions: Direct3D clip space with depth inverted (`IsDepthBufferInverted` is true: 1 is near), row 0 on top, no
half-texel offset. Views are made from 64 formats (`nativeSurfaceFormat`); depth textures are typeless with a
depth and a colour view.

## Swap chains

This is the original's. The enhanced build replaces nearly all of it: [presentation.md](presentation.md).

`Initialize` (1801897C0): `CreateDXGIFactory` (DXGI 1.0), the first adapter, `D3D11CreateDevice` with no flags and feature
levels 11.0, 10.1, 10.0. A device without 11.0, a GTX 560 or a GTX 590 gets the quality limits called "compute".
`MakeWindowAssociation(NO_PRINT_SCREEN)` leaves Alt+Enter to DXGI.

Window modes are `CRenderConfig`'s `Fullscreen` and `Borderless` (`GetWindowMode` 18011F240: 0 full screen, 1 window,
2 borderless). Display modes come from `systemdetection64.dll` (`CRenderCaps::DetectAvailableResolutions` 18018B1F0): sizes of
800 and wider with 32 bits, each with its refresh rates as whole numbers, in vectors that grow. Nothing here limits the
rate or the number of modes. The monitor's size is taken to be the largest width and height among them. A new profile's
resolution is chosen by a score for the graphics card (`FetchOptimalResolution` 1819AAD10): the first of the monitor's
aspect ratio between 0.48, 0.92, 1.76, 2.07 or 2.3 million pixels and twice that. The program doesn't declare itself DPI-aware.

There is one swap chain for each window, in `m_swapChains`; `GetSwapChain(window)` hands out counted slots and
`GetSwapChainSurface` makes the swap chain at its first use. Its description is `SetupVideoMode`'s (180179310):

| | |
|---|---|
| Buffers | 1, or 2 with `UseTrippleBuffering` (the front buffer isn't counted) |
| Swap effect | `DISCARD`, the copying model. No flip model, no tearing flag |
| Format | `B8G8R8A8_UNORM`; written gamma-encoded, no sRGB view |
| Flags | `ALLOW_MODE_SWITCH` |
| Samples | 1; `SetupMultisampling` raises it if the quality asked for exists |
| Refresh rate | the setting / 1 |
| Size | the resolution setting; the window's client area when `m_useWindowSize` (editor, desktop resolution) |

`Flip` (18018F100), once for each swap chain:

1. unbinds target 0 and depth; waits for the device (`SetDeviceAccess(Render, Flip)`, a spin);
2. `Present(m_vSyncInterval, 0)`; the interval is the renderer configuration's copy of the `VSync` setting. The
   `VSyncWindow` tear percentage is ignored on PC;
3. `CommitDefaultState`; result to `EReadyLevel`: occluded is not ready, device reset is reset, any other failure is
   lost. `GetReadyLevel` then polls with `Present(0, TEST)`;
4. releases pooled textures whose 500 frames are over: at most two, and one staging copy;
5. `ResizeSwapChainSurfaces`, `UpdateIsInFullscreen`, `UpdateIsBorderless`; gives the device back.

**Resize.** `ResizeSwapChainSurfaces` (18018CB70) compares each chain's size and refresh rate with the wanted ones every
frame. When they differ it makes a new swap chain while the old one still exists, leaving and entering full screen around it and
minimizing and restoring the window. A flip-model chain can't be made that way: one window can have only one. Resize
its buffers instead, after dropping `m_texture` and `m_surface`. `OnResizeSwapChainSurfaces`, called by the window
procedure, does call `ResizeBuffers`, without dropping them.

**Window modes.** Full screen is `SetFullscreenState` on the first swap chain only (`ResetDevice`, or following DXGI's own
switch in `UpdateIsInFullscreen`); the window hears of it by message 0x793. `UpdateIsBorderless` (180179D50) changes the
window's style on one frame and its size and position on the next, from the render thread, only when
`CPlatformContext`'s byte at +0x28 allows it.

**Who changes the mode.** A changed setting makes `SAR_NeedsReset` (1802FAAE0, engine thread) true, and `ResetDevice` runs while
the render thread is idle. Alt+Enter reaches both DXGI and the game (`WndProc` → `ToggleFullscreen` 18030B4A0); only DXGI's switch
has an effect, which `UpdateIsInFullscreen` follows. It follows the loss of full screen by Alt+Tab the same way, so
the game stays in a window afterwards. A device that is really lost is never made again: `SynchronizeAndRender`
(18034A3F0) loops for as long as `GetReadyLevel` says so.

**Who refers to the back buffer.** `m_texture` and `m_surface` of the swap chain's slot. The renderer takes it from
`GetSwapChainSurface` for the time of a view (`RenderAllActiveViewport` 1802BC320) or to read its size (180292940, 180292A30).

**Latency.** The layer never asks for `IDXGIDevice1`, so `SetMaximumFrameLatency` is not called: DXGI's default of three queued
frames holds. The only limit is `CGPUTiming` (1803EBC10): with `GPUMaxBufferedFrames` = n > 0 it ends an event query
after each `Flip` and, before a frame, sleeps (`Sleep(0)`) until the query n + 1 frames back is done. The setting is 0
unless a configuration file changes it. `m_maxFrameInQueueForGPU` is 1 and nobody reads it here.

## Threads

- Everything goes to the **immediate context**. A deferred context is created and never used: `m_useDeferredContext`
  (+0x4C) is only ever 0. No command list is made or executed; `IsMultithreadingSupported` has no effect on this layer.
- The render thread (`CSceneRenderer::RenderLooped_Threaded`) owns the device: it runs the queued resource commands
  (`C...RenderResource...Command::Execute`), draws, and calls `Flip`.
- `ms_blockDeviceAccessCS` is not a lock around calls. It passes the device between `Render`, `Flip` and
  `SceneRendererFacade::BlockRenderThread`, and all of it spins.
- The device is free-threaded (no `SINGLETHREADED`), so resources and views can be made on any thread. Nothing guards
  the views' maps in `CTexture`, nor `CTexture::Lock` and the buffers' `Lock`, which map on the immediate context.
- The window's thread calls `OnResizeSwapChainSurfaces` directly, while the render thread may be drawing.

`Lock` with `ReadOnly` copies to a staging resource and maps it at once: it waits for the GPU to drain. Dynamic data uses
`Discard` and `NoOverwrite`.

## Direct3D and DXGI outside this layer

Imports: `CreateDXGIFactory`, `D3D11CreateDevice` (here only), `D3DReflect` and `D3DGetInputSignatureBlob`
(`D3DCOMPILER_43`), the NVIDIA GFSDK libraries, Bink. Found by following every call of slots +008, +010 and +018 on
`ms_instance` or an `IDeviceObject` in the code; the context's own functions are `_Get...` (+010) and `Get...Immediate...` (+018).

| Function | What it does |
|---|---|
| `CConstantBuffer` 180120130, 18011F440, 18011F4A0 | creates a buffer; `Map(DISCARD)`, `Unmap` |
| `CGPUTiming` 1803EBC10, 1803C6530, 1803E2F80 | event queries: `CreateQuery`, `End`, `GetData` |
| `CHBAORenderer` 1802FD3E0, 1803062C0, 180306350 | blend state; hands device and context to GFSDK_SSAO |
| `nvTXAA::CNvidiaTXAAManager` 1802F88B0, 1802F8980 | device and context to GFSDK_TXAA |
| `nvGodrays::CNvidiaGodraysManager` 1802FD6F0, 180317440 | device and context to GFSDK_GodraysLib |
| `nvPCSS::CNvidiaPCSSManager` 1802FD790, 1803066D0 | device and context to GFSDK_ShadowLib |
| `CNvidiaFurManager::RenderIntoGBuffer` 180317100 | binds targets with `OMSetRenderTargets` behind the cache's back, calls the fur library |

The libraries take only Direct3D 11 objects: without a translation layer each needs a replacement, or its option off (HBAO,
TXAA, god rays, PCSS, fur). DirectXTex is linked in and makes textures from DDS data (`DirectX::CreateTexture` 181BF3510,
called by `CTexture::Initialize`); `CShaderHandler` and `CSamplerStateQualityLevel` are in the layer's address range and
use device and context freely.
