# Builds

| id | What | Linked | Symbols |
|---|---|---|---|
| (to be added) | **Target**: latest Uplay PC release, x64 | | none expected |
| `pc_proto` | PC x64 prototype, `KIV-FCC-PC-138.0`, code changelist 559359 | 2014-09-20 | MAP with every decorated name |
| `x360_release` | Xbox 360, configuration Release | 2014-10-17 | full private PDB |
| `x360_master` | Xbox 360, configuration Master (`default.xex`) | 2014-10-17 | full private PDB |
| `x360_retail`, `x360_profile` | Xbox 360, configurations Retail and Profile; pinned, not analysed | 2014-10-17 | full private PDBs |

The four Xbox 360 configurations were linked within 70 seconds of each other from one tree (`R:\fcc-rockies`). They
differ in what is compiled in: `.text` is 30 MB in Master, 35 in Retail, 36 in Profile and 47 in Release, which keeps
asserts and debug code (4,906 source paths in its strings against Master's 244). Release is the primary reference
because it has the most functions, names and strings and the least folding; Master is closest to what shipped.

The drop also holds each XEX, an XDB, and `UplayBrowser.exe` with its PDB (a separate program, June 2014).

## The PC prototype

The game is `FC64.dll` (image base 0x180000000), started by `FarCry4.exe`. The MAP lists 173,028 function addresses.
The DLL is not in R2 yet; until it is, only the MAP is used. It has the target's architecture and platform layer, so
it is the bridge: names and sources come to it from the Xbox 360 PDBs by symbol name, and go from it to the target by
matching x64 code against x64 code.

## Unity build

The game code is compiled as jumbo files (`Unity1.obj` to `Unity29.obj`), so an object file says nothing about a
function's source. The PDBs' line tables do: they name 13,462 files. The original tree is `code/` (engine and game:
`core`, `engine`, `engineservices`, `game`, `crygame`, `fcx`, `graphicsrenderer`, `physics`, ...) and `external/`
(Havok, the Dare sound engine, Storm and RendezVous networking, Quark, Gear, platform SDKs).

## Compiler

Xbox 360: linker 10.10 (VS2010 for Xenon), PowerPC. The PC build's compiler is to be read from the DLL's Rich header.
