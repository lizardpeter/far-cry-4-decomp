# Booting the game: what happens, what stops it, what to reconstruct first

Tried with the PC prototype under Wine 9 on a software renderer.

## Result

| Step | Result |
|---|---|
| Every DLL loads: `FC64` (single DLL), `FC_rt64`, and the modular Release build | works |
| Direct3D 11 device | feature level 11_0, BC6H/BC7 and the depth formats supported |
| `InitializeUplayAndSteam` | **stops here**, in all three |
| Engine start-up, renderer, menu | not reached |
| `Editor_r64.exe` | runs, engine and renderer included, with patched copies of some files: [editor.md](editor.md) |

`RunGame` (`fclaunch/main.cpp:330`) returns when that function fails, without a message. With `bin/distribution.steam` and
`steam_api64.dll` present it wants a running Steam client; otherwise `UPLAY_Startup` must succeed, which needs the Uplay
client. That is the store's ownership check. In the enhanced build it is patched out (`P0003`–`P0005`: `VerifyUplayDll`
no-op, `CSteamClient::IsSteamVersion` false, the 35 `UPLAY_*` import thunks replaced by in-process stubs), so the
prototype enters `InitDuniaEngine` with neither client running and no `distribution.steam`; on Windows it was followed
as far as `CEngine::InitializeCore` (with `systemdetection64.dll` beside the exe). The prototype's own log of a good run
(`Output/x86-x64/nomad_d3d11_log.txt`) shows what follows it.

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
