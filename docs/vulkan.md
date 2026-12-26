# The Vulkan renderer

`enhanced/vulkan/` draws the game with Vulkan 1.3 instead of Direct3D 11. It takes the place of the engine's own device
layer ([device3d.md](device3d.md)): the engine asks for buffers, textures, states and draws, and gets Vulkan's. Nothing
imitates Direct3D's interfaces. **It is off, and has never drawn a frame of the game**: `renderer=1` in
`fc4_enhanced.ini` turns it on. With `renderer=0`, the default, none of its functions is installed.

## Status

| Part | State |
|---|---|
| Shaders to SPIR-V | all 23,124 convert and pass `spirv-val`; results compared with another converter's on a sample |
| Device, memory, frames, swap chain, pipelines | done, tested off screen and in a window on a software driver |
| The device's 104 virtual functions | all there: 38 written for Vulkan, 66 the original's, which touch only its fields |
| Textures, buffers, states, samplers, shader parameters, queries | done, tested through the engine's functions |
| Streaming: a mip level more or less | done, tested |
| Presentation: one frame queued, frame limit, vsync, tearing, full screen, Alt+Enter | done, tested in wine |
| Reflex | the calls and their order tested; `VK_NV_low_latency2` itself needs an NVIDIA GPU |
| Pipelines made ahead by worker threads | done, tested |
| In the game | **untested**: needs a Windows machine with a GPU |
| NVIDIA's HBAO+, TXAA, god rays, PCSS, HairWorks | the game's own effect runs instead: the libraries take only Direct3D objects |
| Bink videos ([video.md](video.md)) | drawn through `CTexture` (staging textures, `CopyResource`), which is replaced; untested |

Not done. Each writes one line to `fc4_enhanced.log` when the game first needs it:

- lines with neighbours; a copy between two staging textures;
- a second window; more than one instance per step of vertex data;
- border colours but transparent black, opaque black and white;
- anything that still asks for the Direct3D device, context or state cache;
- the frame recorder (`CFrameRecorder`) at `Flip`: no line, it isn't called.

Two things aren't there because this build of the game can't reach them. Tessellated draws: its shader archive has no
hull, domain or geometry shader. Drawing to a volume texture: none is made with that use, compute shaders write them.
Either would write its line too.

## Files

| | |
|---|---|
| `shader_convert` | Direct3D byte code to SPIR-V |
| `vk_api`, `vk_platform*` | the function table; what is needed of Windows |
| `vk_device`, `vk_resources`, `vk_format` | device, memory, frames, uploads, swap chain; buffers and images; formats |
| `vk_commands`, `vk_pipeline` | recording: bindings, passes, barriers, pipelines found by the state in force |
| `vk_objects`, `vk_context` | what the engine's device pointers point at, and what is bound |
| `engine/` | the replaced functions of the engine, by class |

`engine/` has a class derived from the original's for each, without fields of its own. Its functions carry the
original's decorated name after `vulkan$`; `tools/build_enhanced.py` puts them in `vulkan_redirects.tsv` and the
runtime installs them only with `renderer=1`, after and over any other patch of the same function. The patches are
P0070 to P0077.

An engine structure keeps its size and fields. A field such as `CTexture::m_nativeResource` holds a counted object of
`vk_objects.h`, whose method table has a working `AddRef` and `Release`, for `com_ptr`. Any other method stops the
game at once and says which: a function that still speaks Direct3D.

## Shaders

Models 4.0, 4.1 and 5.0; vertex, pixel, compute. Registers are untyped (four 32-bit words), as in the byte code.

- Each stage has a descriptor set, vertex 0, pixel 1, compute 0: `b0`-`b15` at 0, `s0`-`s15` at 16, `t0`-`t63` at 32,
  `u0`-`u7` at 96, hidden counters at 104. So `t16` to `t19` work, which the original's cache of 16 lets run into its
  constant buffers (B0043).
- Raw and structured buffers are storage buffers, typed ones texel buffers. An empty slot is a null descriptor: reads
  0.
- Depth stays inverted, 1 near, with Direct3D's 0 to 1 range. Up is up through a viewport of negative height.
- Constant buffers, textures and samplers are found **by name** by the original's
  `CShaderData::ExtractParameterRequirements`. It asks `D3DReflect`, which only parses the byte code and needs no
  device.
- Two things differ. A pixel position taken at the centroid (`linear noperspective centroid` on `SV_Position`) is the
  pixel's centre. The size of a mip level that isn't there is undefined, and not 0.

| Model | Convert and validate |
|---|---|
| `vs_4_0`, `vs_4_1`, `vs_5_0` | 2,433, 1,327, 358 |
| `ps_4_0`, `ps_4_1`, `ps_5_0` | 8,196, 6,650, 3,836 |
| `cs_5_0` | 324 |

In all 69,598 pairs the game draws with, the vertex shader writes every register the pixel shader reads, as the same
type.

## Frames

One frame is recorded while the GPU works on the one before, and none waits behind it. `GPUMaxBufferedFrames` has no
effect. The renderer draws to an image of its own, which is copied to the window.

| | |
|---|---|
| Start of a frame | `WaitForFrameStart` (P0031) as with Direct3D: the present, Reflex, then `max_fps`. Only then is the input read |
| The present is waited for | with `VK_KHR_present_wait`, until the display has it. Without, until the GPU has finished that frame |
| `vsync=0` | tearing (`IMMEDIATE`), else the newest frame at each refresh (`MAILBOX`), else `FIFO` |
| `vsync=1` | `FIFO` |
| Reflex | `VK_NV_low_latency2`: the driver's sleep, and the markers of [presentation.md](presentation.md) with the present's number |
| Full screen | the monitor's mode is changed to the size asked for at `refresh_rate`, only while the game runs; the window covers it and, where the driver allows, has it to itself (`VK_EXT_full_screen_exclusive`). Losing the focus gives it back |

A display that takes no frames (switched off) costs one wait of 250 ms; after that nothing is waited for until it does
again. A lost GPU ends the game with a message: nothing is made again.

Late latch (P0050 to P0053) works on the cameras' constants before they are uploaded, so it doesn't depend on the
renderer. A volatile constant buffer gets new memory at each `Lock`, so what was drawn before stays as it was.

A pass is `_BeginFrame`'s ([device3d.md](device3d.md)): bindings go back to empty, clears are done, targets are bound.
Layouts are tracked for each mip level and slice, so a texture can be read at one level and drawn to at another. A depth
buffer bound read-only can be sampled meanwhile. On GPUs without 24-bit depth (AMD's) it is 32-bit, and depth bias is
then not quite the same size.

## Pipelines

Vulkan compiles shaders together with the state they are used with, which takes milliseconds to tenths of a second. Depth,
stencil, culling, depth bias and topology are set by commands, so what is left is: the two shaders, vertex layout, blend
state, target formats, samples, wireframe and depth clamp. In order of preference:

1. **Used before.** `fc4_vulkan_draws.bin`, in the game's `Saved`, describes every pipeline the game ever drew with, and
   worker threads compile each as soon as its shaders are loaded. `fc4_vulkan_pipelines.bin` is the driver's own cache of
   the results. Descriptions not used for 20 starts are dropped.
2. **Linked.** With `VK_EXT_graphics_pipeline_library` each shader's part is compiled when the shader is loaded, also
   by a worker. A draw links two parts, which takes well under a millisecond, and a worker then makes the pipeline in one
   piece, which runs faster and takes over at a later draw.
3. **On the spot.** What is still missing is compiled by the thread that draws, or waited for if a worker is at it (which
   gets priority). No draw is left out for it.

The workers are half as many as the processors, 6 at most, and get only time that the game leaves. After five seconds
without work they write both files, and to the log how many pipelines there are, how often the game waited and how long,
and how many draws were lost for any reason. The files can be deleted.

On the software driver, 49 new pipelines cost 3 to 5 ms in all when linked and 46 ms when compiled on the spot; on the
next start none is waited for. How much memory the parts of all shaders of a level take on a real driver isn't known.

## NVIDIA's effects

`CRenderConfig::UpdateCurrentQualityNoCallback` (180149E30) works out the settings in force after a change of quality
level or in the menu. With Vulkan, what it leaves is changed, and the log says so:

| Setting | Asked for | Used |
|---|---|---|
| `SSAOLevel` | 6, HBAO+ | 2, SSBC |
| `GodRaysLevel` | 2 | 1, in the volumetric fog |
| `FurLevel` | 2 | 1 |
| `EnableNvidiaPCSS` | 1 | 0, the ordinary soft shadows |
| `AntiAliasingMode` | 5 and 6, TXAA 2x and 4x | 1 and 2, MSAA 2x and 4x |

These are the fields the game keeps its settings in, so after going back to Direct3D the effects may have to be chosen
again in the menu.

## Tests

    python3 tests/enhanced/vulkan/corpus.py <data_win32>       every shader: converts, valid
    python3 tests/enhanced/vulkan/compare.py <data_win32> ...  a sample: the same results as vkd3d-shader's
    python3 tests/enhanced/vulkan/run.py <data_win32>          triangle, other level, swap chain, pipelines
    python3 tests/enhanced/vulkan/engine.py <data_win32>       the engine's functions, in wine

They need the game's `shadersobj` archive and say so without it. The job `vulkan` of `.github/workflows/enhanced.yml`
fetches it and runs all but `compare.py` on Ubuntu with its packages alone (Mesa's software driver). The last two run under the Khronos validation layer
with synchronisation checks, and any message is a failure. `tests/enhanced/run.py` doesn't run them.

`engine.py` builds a Windows program from the renderer and `src/`'s device layer, patches the replacements over `src/`'s
functions as the DLL does over the game's, and calls them as the game does: `CShaderHandler::Begin`, parameters, a draw,
a copy to a staging texture, `Lock`. It needs a wine prefix and a display, for instance:

    Xvfb :77 & DISPLAY=:77 WINEPREFIX=... VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json python3 ...

The frame limit, vsync, Alt+Enter, full screen and Reflex's markers (against a made-up driver) are tested there too.

What it can't show: that nothing in the game goes around the replaced functions, that every texture and state the game
uses is handled, how fast it is, and anything about a real GPU's driver.

## Next

1. Start the game with `renderer=1` on Windows and read the log. Expect the first stop in something that isn't replaced.
2. On GPUs: `VK_KHR_present_wait`, `VK_NV_low_latency2`, exclusive full screen and pipeline libraries have only been
   run where the software driver has them, which is the last alone.
3. Ship a `fc4_vulkan_draws.bin` from a whole playthrough, so that the first start doesn't have to learn. It names the
   GPU it was made on, because of the formats, and is ignored on another; that would have to go.
4. Vulkan versions of the NVIDIA effects, should the game's own not do.
