# Builds

| id | What | Linked | Symbols |
|---|---|---|---|
| (to be added) | **Target**: latest Uplay PC release, x64 | | none expected |
| `pc_proto` | PC x64 prototype, `KIV-FCC-PC-138.0`, code changelist 559359 | 2014-09-20 | MAP with every decorated name |
| `pc_proto_profile`, `pc_proto_rt` | The prototype's other single-DLL configurations (`FC_p64.dll`, `FC_rt64.dll`); pinned, not analysed | 2014-09-20 | none |
| `x360_release` | Xbox 360, configuration Release | 2014-10-17 | full private PDB |
| `x360_master` | Xbox 360, configuration Master (`default.xex`) | 2014-10-17 | full private PDB |
| `x360_retail`, `x360_profile` | Xbox 360, configurations Retail and Profile; pinned, not analysed | 2014-10-17 | full private PDBs |

The four Xbox 360 configurations were linked within 70 seconds of each other from one tree (`R:\fcc-rockies`). They
differ in what is compiled in: `.text` is 30 MB in Master, 35 in Retail, 36 in Profile and 47 in Release, which keeps
asserts and debug code (4,906 source paths in its strings against Master's 244). Release is the primary reference
because it has the most functions, names and strings and the least folding; Master is closest to what shipped.

The drop also holds each XEX, an XDB, and `UplayBrowser.exe` with its PDB (a separate program, June 2014).

## The PC prototype

The game is `FC64.dll` (image base 0x180000000, 37 MB of code, no protection), started by `FarCry464.exe`. The DLL and
`FC64.map` are from one link: the timestamps agree, and all 125,281 function starts in the DLL's `.pdata` are functions
in the MAP, which lists 173,028 addresses. It has the target's architecture and platform layer, so it is the bridge:
names and sources come to it from the Xbox 360 PDBs by symbol name, and go from it to the target by matching x64 code
against x64 code.

The drop also has the engine as separate Release DLLs (`Core_r64`, `Engine_r64`, `Game_r64`, `CryGame_r64`,
`FcxAI_r64`, `Physics_r64`, `GraphicsRenderer_r64`, `Editor_r64.exe`, ...), linked the same evening. They export
thousands of decorated names (`Engine_r64.dll` 8,192, `Game_r64.dll` 7,050) and show each module's boundary. Not used
yet, nor pinned in `target.toml`.

## Unity build

The game code is compiled as jumbo files (`Unity1.obj` to `Unity29.obj`), so an object file says nothing about a
function's source. The PDBs' line tables do: they name 13,462 files. The original tree is `code/` (engine and game:
`core`, `engine`, `engineservices`, `game`, `crygame`, `fcx`, `graphicsrenderer`, `physics`, ...) and `external/`
(Havok, the Dare sound engine, Storm and RendezVous networking, Quark, Gear, platform SDKs).

## Compiler

Xbox 360: linker 10.10 (VS2010 for Xenon), PowerPC. PC prototype: linker 12.0. Its Rich header counts
1,371 C++ objects from VS2010 SP1 (build 40219) and 240 from VS2012 Update 4 (build 61030); which of them the game's own
code is has not been established. The game imports the VS2010 C runtime (`MSVCR100.dll`).
