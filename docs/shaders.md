# Shaders

How the PC prototype finds, loads and binds its shaders, and what a Vulkan renderer has to do with them. Counts are over
all shaders in `data_win32/shadersobj.dat`, made with `tools/shaders.py` (`stats`, `names`, `list`, `show`, `get`).
Addresses are FC64.dll's. Nothing is compiled at run time.

## Files

| File | Archive | What it is |
|---|---|---|
| `engine\shaders\obj\index.<part>` | shadersobj | for each variation, which compiled file it uses |
| `engine\shaders\obj\h<NN>\x<NNNNNNNN>.<part>` | shadersobj | one compiled part. NN is the number's low 7 bits, in hexadecimal (`GetHashedName`, 18015A4E0) |
| `engine\shaders\fastinitdata.bin` | common | the IDs of all variations and what their bits mean |
| `engine\shaders\usage.bin` | common | 3,219 variation IDs (64-bit, little-endian) requested at start-up (`CShaderPreloadCommand`, 18015CB20) |
| `engine\shaders\samplerstates.xml` | common | 55 named sampler states, each with quality levels |
| `engine\shaders\materialdescriptors\*.xml` | common | each material type's parameters, its shader family, and which define a parameter turns on |

Archives: [archives.md](archives.md). In a `.fat` entry the last 12 bytes are three dwords: size << 2 | method; offset >> 2;
offset's low 2 bits << 30 | packed size. Method 0 is stored (the size is then 0), 1 is LZO1X.

Parts (`ShaderPart::Type`, names at 182C14480): `vso pso vds pds cso gso hso dso rs dep`. The game has these:

| Part | Files | Bytes | Variations in its index |
|---|---|---|---|
| vso vertex | 4,118 | 32.8 MB | 69,598 |
| pso pixel | 18,682 | 161.7 MB | the same 69,598 |
| cso compute | 324 | 1.4 MB | 701 |
| rs render states | 249 | 45 KB | 42,124 |
| hso, dso | 0 | | empty indexes |

There is no index for vds, pds, gso and dep. The shipped game has no geometry, hull or domain shaders, although the code
handles them.

**Index file** (`CShaderCache::CIndex::Load`, 18015EEB0), little-endian: the file's size; a chunk header (`HEAD`, version
13 << 16, chunk size, content size, child count); in the content a count, then that many pairs of CRC-32 of the variation's name
and number of its file, sorted by CRC. A big-endian copy loads too (flag at `CShaderCache`+0x274, off on PC).

**vso, pso, cso** are plain DXBC containers, no header of the engine's. Chunks: RDEF, ISGN, OSGN, SHDR (18,597) or SHEX
(4,527), STAT; 9 have SFI0. Reflection data isn't stripped, and the engine needs it.

**rs** is text, one `State=Value` a line: cull, depth, stencil, blend, colour write, alpha test. It goes through
`ConvertRenderStatesData` (18016FDD0) and `CRenderStatesLoader::LoadRenderStates` (1801818E0).

**fastinitdata.bin** (180162D10, 180172C30), big-endian: version 5; 71,170 IDs of 8 bytes; 195 families; `AllOk`. The
`Families` class of `tools/shaders.py` reads all of it. A family whose name ends in `:PC` carries extra fields. Fields
without a known name are read and skipped there.

## Variations

A shader ID is 64 bits:

- bits 0 to 8: the family (one `.fx`), counted from 1;
- bits 9 to 30: options every family has, in the order of `meta\commonoptions.xml`: SHADOW 9, RECEIVE_SHADOWS 10,
  RECEIVE_SINGLE_CASCADE 11, USE_SHADOWMAP_TEXTURE_ARRAY 12, DEPTH 13, WRITEZ 14, INSTANCING 15, VERTEX_CST_INSTANCING 16,
  TBUFFER_INSTANCING 17, SKINNING 18, SUN 19, OMNI 20, DIRECTIONAL 21, SPOT 22, ALPHA_TEST 23, PICKING 24,
  PROJECTED_TEXTURE 25, OUTPUT_GBUFFER 26, OUTPUT_MOTION_VECTORS 27, PARTICLES_SMALL_BUFFER 28,
  VOLUMETRIC_LONG_RANGE_SHADOWS 29, PRECISE_VERTEX_POSITIONS 30;
- from bit 32: the family's own options. One with values holds value + 1 in several bits, 0 for absent.

The name (`MakeShaderName`, 180151D90) is the family's name, then for each option that is set, in the order of the options'
CRC-32, `_` and its place in the family's define table, plus `-<value>of<largest>` for one with values. Its CRC-32 is the
key in the index. Checked: the names made from the 71,170 IDs give every key of every index, 69,598 of vso and pso, 701 of cso
and 42,124 of rs. The 741 IDs without a vertex or compute shader are 611 PICKING ones (editor) and 130 that only have render states.

How a draw gets its ID:

1. A material names its type; the descriptor gives the family (`Mesh_Generic_FC3`). A parameter that is set and has
   `useDefine` adds that define to the material (`mrl::SetupDefine`, 1803A4B50).
2. `OnUpdateSceneMaterialPrivateData` (1802D5A70) turns family and defines into an ID through `GetShaderOptionBitMask`,
   with special cases per material type. A family that isn't there becomes `Mesh_Error`.
3. A pass adds common options with `MakeCommonShaderID` (18014E650), which first removes what the family doesn't allow with
   that option (`m_validBitMaskForEachBit`): `MakeShadowShaderID` 1802F9680, `MakeDepthShaderID` 1802F96A0. Frame jobs set
   others by name.
4. `CRenderList::RetrieveShaderHandlers` (18015A6E0) ORs the pass's bits into each job, and `GetShaderHandler` (180157100)
   drops common options the family has no variation for (`FilterCommonOptions`) and looks the ID up in the sorted list.

## Loading

`CShaderCache` (shadercache.cpp, reconstructed) has two strategies: synchronous, straight from the archive, used for the
indexes; and asynchronous, through the streaming manager, for everything else.

- `GetShaderHandler` returns null for a shader that isn't there yet and queues its ID. **A job without a shader isn't
  drawn.**
- `CShaderHandlerManager::Update` (18015D7F0), once a frame, takes the queued IDs. Each asks `CShaderCache::GetData` for
  its parts. The same file is asked for once.
- `CShaderCache::Update` (18015D190) makes D3D11 objects from the files that have arrived, newest first, for up to 20 ms a frame, on
  the thread that calls it. Making one runs `D3DReflect` over the DXBC.
- When all parts of a variation exist, `OnShaderHandlerPartsLoaded` (18015FA80) builds the `CShaderHandler`.

## Binding

There is no fixed register for anything. Per shader, `CShaderData::ExtractParameterRequirements` (180190860) reads names and slots
from RDEF, and draws go by name:

- **Constant buffer** = a parameter provider class: `CViewportShaderParameterProvider`, `CSceneTransformParameterProvider`,
  or the material type (`Generic_FC3`). The provider owns one D3D11 buffer, refreshed when it is marked dirty, and it is
  bound at whichever slot the shader has for that name (`SetParameters` 1801872A0, `GatherParameterData` 180184260).
- **Constants** are `_Name` in HLSL and `Name` in the engine (one leading underscore dropped). Types float, int, bool and
  uint only.
- **Textures** match a provider's member once `WithState`, `__TexObj__` and `_TextureObject` are cut off the name. Typed, structured and
  raw buffers match by their name as it is.
- **Samplers** come from the family's table or `samplerstates.xml` by name without `__SampObj__`
  (`SetupSamplers`, 180185500). One named `...WithState` takes its state from the provider, as `...State`; 141 bindings do. The
  engine sets the n-th sampler listed at register n, which holds in every file.
- **Vertex inputs** go by semantic, case-insensitively: position, normal, texcoord, color, fog, psize, blendweight,
  blendindices. The input layout is made against the shader's input signature.

195 constant buffer names occur, and each has **one layout in all shaders that use it**, `$Globals` excepted (4 layouts, 120
shaders). So a C++ struct per name is enough, and constants never need to be matched per shader. The view's buffer,
`CViewportShaderParameterProvider` (912 bytes), is in 17,591 of 23,124 shaders, always at ps0, ps1 or vs0. It holds view, projection
and their products and inverses: the one buffer that late latching has to rewrite before submission.

Most of each kind in one shader:

| | constant buffers | textures and buffers | samplers | UAVs |
|---|---|---|---|---|
| vertex | 8 | 5 | 2 | 0 |
| pixel | 8 | 20 | 14 | 1 (at u4, with 4 render targets) |
| compute | 3 | 6 | 1 | 8 |

81 pixel shaders use t16 to t19 (terrain burn and virtual textures). D3D11 allows that, but the engine's state cache has 16 texture
slots: see the bug table. No resource is an array of bindings, and no shader uses more than 6,016 bytes of constant buffers.

Resource kinds: 2D 85,337 float and 923 uint; 2D multisampled 3,585; cube 1,345; 3D 1,287; 2D array 895; typed buffer
1,512; structured 901; raw 203. UAVs: 1,995 2D, 16 3D, 3 2D array, 11 structured, 8 raw.

## DXBC to SPIR-V

| Model | vertex | pixel | compute |
|---|---|---|---|
| 4.0 | 2,433 | 8,196 | |
| 4.1 | 1,327 | 6,650 | |
| 5.0 | 358 | 3,836 | 324 |

The 23,124 files are all different, so each is translated once. 69,598 variations use 43,310 pairs of vertex and pixel shader, 45,282
with their render states: an upper bound for the pipelines, before vertex and target formats. Do the translation offline or
at install, and key it by part and file number.

What occurs, by shaders that use it (114 different opcodes, 20 of them declarations):

- **Straight arithmetic**, nearly all of it: mul, mad, add, dp2 to dp4, rsq, div, min and max, movc, sincos, integer and
  conversions. Needs D3D's rules where SPIR-V leaves results open: ftoi and ftou saturate and turn NaN to 0, shifts use 5 bits of the
  count, min and max prefer the number over NaN, division by zero gives infinity.
- **Untyped registers.** Up to 84 temporaries, 248 shaders with indexed ones, 915 with dynamically indexed constant buffers
  (skinning, instancing), 109 with an immediate constant buffer.
- **Structured control flow only**: if 4,530, loop 3,991, one switch. No subroutines, no interfaces.
- **Sampling.** sample 18,062, sample_c_lz 5,304, sample_l 4,706, ld_ms 3,328, ld 2,443, lod 700, sample_d 410, gather4 33,
  sample_b 7, resinfo 4,101; texel offsets in the extended opcode token. Textures and samplers are separate: bind them as separate
  descriptors. 5,322 comparison samplers.
- **Multisampling is compiled in**: 2 and 4 samples have their own shaders. SV_SampleIndex 29, SV_Coverage output 516.
- **Pixel stage**: discard 12,163 (derivatives after it must go on: demote to helper), early depth test 829, SV_Depth 73,
  SV_DepthGreaterEqual 29 (conservative depth), coarse derivatives 1,043, centroid interpolation 13,740, flat 489. Render
  targets: one 12,794, four 3,998, five 1,024, none 99.
- **Vertex stage**: SV_ClipDistance written by 1,928 vertex shaders and declared by 15,043 pixel shaders. SV_InstanceID 516, SV_VertexID 491: in Vulkan
  both include the base, in D3D they don't.
- **Compute**: groups of 8x8x1 in 223 of 324; thread group shared memory and sync in 149; atomics in fewer than 15; typed UAV loads
  in 67 (needs reads without a format or known formats); f16tof32 and f32tof16, bfi, ubfe, countbits as they are.
- **Bindings.** Slots repeat between stages and kinds, so offset them per kind, or give each stage its set. SPIR-V locations: outputs of
  the vertex shader and inputs of the pixel shader match by register, as in D3D.
- **Coordinates.** Flip y with a negative viewport height, not in the shaders. Depth is 0 to 1 in both.

RDEF's strings must survive the translation in some form (a table of name, kind, slot per file), or the engine can't bind.
