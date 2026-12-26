# Booting the game: what happens, what it needs, what to reconstruct first

The PC prototype runs from start to the campaign's first scene in real-time 3D (Pagan's dinner table) with the enhanced DLL,
under Wine 9 on a software renderer (llvmpipe) and 2 processors. Without the DLL it stops at the store check.

## Result

| Step | Result |
|---|---|
| Every DLL loads: `FC64` (single DLL), `FC_rt64`, and the modular Release build | works |
| `InitializeUplayAndSteam` | the original **stops here**. Patched out in the enhanced build (`P0003`-`P0005`) |
| Engine start-up, renderer, `CXGame::Run` | works |
| Logos, title screen, main menu | works; "service is not available" after the title is the login without a server |
| New campaign game, `START (OFFLINE)` | the world loads; the opening is a movie (`cin_100_010.bik`). `skip` ends it and the scene after it ([commands](enhanced-build.md#commands)) |
| The scene after it | drawn right, at half a frame a second on 2 processors without a GPU |
| Player control | walking, looking, aiming, firing and reloading work |
| Sound, save games | not tried |
| `Editor_r64.exe` | runs, engine and renderer included, with patched copies of some files: [editor.md](editor.md) |

`RunGame` (`fclaunch/main.cpp:330`) returns when the store check fails, without a message. With `bin/distribution.steam` and
`steam_api64.dll` present it wants a running Steam client; otherwise `UPLAY_Startup` must succeed, which needs the Uplay
client. The prototype's own log of a good run is `Output/x86-x64/nomad_d3d11_log.txt`.

## What it needs

All in R2 under the prototype's folder, next to the keys in `target.toml`, with the same paths as here.

| Files | Without them |
|---|---|
| `bin/`: `FarCry464.exe`, `FC64.dll`, `bink2w64` (or the enhanced build's stand-in, [video.md](video.md)), `uplay_r1_loader64`, `GFSDK_ShadowLib.win64`, `GFSDK_TXAA.win64`, `GFSDK_GodraysLib.x64`, `GFSDK_SSAO.win64`, `GFSDK_HairWorks.win64`, `version.xml` | doesn't start |
| `bin/systemdetection64` | without the enhanced DLL it faults in `InitializeCore`; with it the file isn't used ([hardware.md](hardware.md)) |
| `data_win32/`: `common`, `patch`, `installpkg`, `shadersobj`, `sound`, `sound_english`, `ige` (each `.fat` and `.dat`) | |
| `data_win32/worlds/multicommon/`: `multicommon`, `_english`, `_vistas`, `_hd` | "Operation Error" at start-up; without `_hd`, "File system failure" |
| `data_win32/worlds/fcc_main/`: `fcc_main`, `_english`, `_vistas`, `_hd` | no campaign |

About 28 GB. The tables of contents (`.nfo`) aren't read.

## Running it under Wine

- **A display with real refresh rates.** Xvfb reports 0 Hz and the game ends with "Could not find suitable display settings!".
  Wine's virtual desktop has 60 Hz modes: `wine explorer /desktop=fc4,1280x720 FarCry464.exe`, from `bin`.
- **Two processors.** The original hangs at its first frames ([bug B0246](../records/bugs.tsv)). P0060 fixes that; without
  it, `-threadcount=8 -cpuaffinities=off`.
- **Direct3D.** Wine's own (OpenGL) draws it. With DXVK 2.5.3 on llvmpipe the one start that was tried stayed black.
- **Speed.** `Documents/My Games/Far Cry 4/Player/GamerProfile.xml` (enhanced build: `Saved/Player/`), written at the first start: `Quality="low"` and 800x600
  make the menus usable. Game time runs at 0.1 s a frame at most, so a scene at half a frame a second
  takes 20 times as long.
- **Input** must be held for longer than a frame: a tap of a key falls between two at this speed.

## Start-up order

From the call graph of `InitDuniaEngine` (1819A8730), `CEngine::InitializeCore` (180853710) and `CEngine::Initialize`
(18085B3F0):

1. **Core**: threads, Quark (reflection), `CNomadPath`, `CFileManager`, `CNomadArchiveManager`, `CDynamicTypeFactory`,
   `InitArchives`
2. **Engine services**: configuration objects, localisation, hardware detection
3. **Window and input**: `RegisterWindow`, `CreateWindowObject`, `CGamePadConnection`, `CRenderConfig`
4. **Renderer**: `CShaderCompileOptions`, `Create3DEngine`
5. **Network and sound**: `CEngine::InitializeNetwork`, `CreateSoundSystem`, `CSessionManager`, `COnlineServicesManager`
6. **World**: `CRealTree3DDevice`, entity libraries, archetypes and system, Domino scripts, `CPhysWorld`, `CWorld`
7. **Game**: `CUiManager`, `CGameModeManager`, `MSAnim`, `CFcxGame`, `CAIEngine`, then `CXGame::Run`

## Targets, in that order

Each stage can be tested without the whole game: function against function in the emulator, and against the real data.

1. **File system and archives** (`code/core/file`: `archive.cpp`, `archivemanager.cpp`, `file.cpp`, `filemanager.cpp`;
   `code/core/strings/pathid.cpp`). Everything else loads through it, and it unlocks reading all the game's assets.
2. **Core containers, strings and `CStringID`**, which every later file uses.
3. **Binary object data** (`code/core/serialization`, `code/core/xml`, `code/engineservices/nomadobject`): the format of
   configuration, archetypes and entities.
4. **Window, render configuration, `Create3DEngine`**: the start of the renderer.
5. **Online services** (`code/onlinesession`): where the store client is used throughout.
