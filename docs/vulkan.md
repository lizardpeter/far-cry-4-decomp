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
| In the game | **untested**: needs a Windows machine with a GPU |
| NVIDIA's HBAO+, TXAA, god rays, PCSS, HairWorks | off: the libraries take only Direct3D objects |
| Bink videos | drawn through `CTexture` (staging textures, `CopyResource`), which is replaced; untested |

Not done. Each writes one line to `fc4_enhanced.log` when the game first needs it:

- tessellated draws (patches), and hull, domain and geometry shaders: the shader archive has none;
- lines with neighbours; drawing to a volume texture; a copy between two staging textures;
- a second window; more than one instance per step of vertex data;
- border colours but transparent black, opaque black and white; Alt+Enter; a change of the display's mode (full screen
  is the desktop's resolution, and the picture is scaled to it);
- anything that still asks for the Direct3D device, context or state cache;
- the frame recorder (`CFrameRecorder`) at `Flip`: no line, it isn't called.

Patches made for `CRenderDeviceD3D11::Flip` or `Initialize` (refresh rate, frame limit, Reflex, late input) don't act
here, because `CRenderDeviceVulkan` has its own: they need their counterpart in `engine/device.cpp`.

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
P0070 to P0076.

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

One frame is recorded while the GPU works on the one before: `Flip` presents and then waits for that one, so input read
after it is as fresh as it can be. `GPUMaxBufferedFrames` has no effect. Without V-Sync a frame is shown at once
(tearing), or as the newest at the next refresh where a driver doesn't offer that; with it, one a refresh. The renderer
draws to an image of its own, which is copied to the window. Full screen is a window over the monitor that has it to
itself where the driver allows. Pipelines are kept in `fc4_vulkan_pipelines.bin` next to the DLL.

A pass is `_BeginFrame`'s ([device3d.md](device3d.md)): bindings go back to empty, clears are done, targets are bound.
Layouts are tracked for each mip level and slice, so a texture can be read at one level and drawn to at another. A depth
buffer bound read-only can be sampled meanwhile. On GPUs without 24-bit depth (AMD's) it is 32-bit, and depth bias is
then not quite the same size.

## Tests

    python3 tests/enhanced/vulkan/corpus.py <data_win32>       every shader: converts, valid
    python3 tests/enhanced/vulkan/compare.py <data_win32> ...  a sample: the same results as vkd3d-shader's
    python3 tests/enhanced/vulkan/run.py <data_win32>          triangle, other level, swap chain; pixels compared
    python3 tests/enhanced/vulkan/engine.py <data_win32>       the engine's functions, in wine

They need the game's `shadersobj` archive and say so without it. The last two run under the Khronos validation layer
with synchronisation checks, and any message is a failure. `tests/enhanced/run.py` doesn't run them.

`engine.py` builds a Windows program from the renderer and `src/`'s device layer, patches the replacements over `src/`'s
functions as the DLL does over the game's, and calls them as the game does: `CShaderHandler::Begin`, parameters, a draw,
a copy to a staging texture, `Lock`. It needs a wine prefix and a display, for instance:

    Xvfb :77 & DISPLAY=:77 WINEPREFIX=... VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json python3 ...

What it can't show: that nothing in the game goes around the replaced functions, that every texture and state the game
uses is handled, how fast it is, and anything about a real GPU's driver.

## Next

1. Start the game with `renderer=1` on Windows and read the log. Expect the first stop in something that isn't replaced.
2. Compile pipelines before they are needed: the pairs and states are known. Now each is made at its first draw, which
   will stutter until the cache is filled.
3. Reflex (`VK_NV_low_latency2` is already asked for), the frame limit and late input in `CRenderDeviceVulkan::Flip`.
4. Replacements for the NVIDIA effects, or their options out of the menu.
