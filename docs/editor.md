# Running the map editor

`Editor_r64.exe`, from the PC prototype, hosts the engine's modular Release DLLs (`Core_r64`, `Engine_r64`, `GraphicsRenderer_r64`,
`FcxGame_r64`, ...). It runs under Wine 9 with a software renderer: the engine starts, the main window opens, a new world and
map can be made, and the Perspective view draws and follows the camera. **The view is still plain grey: no terrain or sky is
visible, and why hasn't been looked into.** No shipped world has been opened. No store check was met on the way.

## What it needs

| Need | Why |
|---|---|
| Visual C++ 2010 SP1 x64 runtime, and Wine told to prefer it (`msvcr100,msvcp100,vcomp100=n,b`) | with Wine's own, .NET dies when a C++ exception unwinds through it |
| Microsoft .NET Framework 4 (`winetricks dotnet40`) | the last step that failed under Wine Mono also had Wine's C++ runtime, so Mono on its own is untested |
| 64-bit `libmysql.dll` (Connector/C 6.1.11) | the prototype ships a 32-bit one |
| Files loaded by name: `dbghelp_x64`, `systemdetection64`, `Api_r64`, `GSF_r64`, `FcxGame_r64`, `FcxAI_r64`, `ToolLauncher_r64.exe` | no import table lists them |
| `bin/toolframework/plugins/`: `ToolFramework_TexCompiler_r64`, `_ShaderGenerator_r64`, `_VistaCompiler_r64`, and the console compiler DLLs they import | `TexCompiler` has `CMaterialProcessor`; without it opening a document crashes. There may be more plugins |
| 8 processors reported to the process | tasks are tied to processor numbers and assert when one doesn't exist |
| Archives unpacked to `data/` as well as mounted | the editor opens many files by path on disk |
| `data/editor/skins/default.xml`, `data/engine/engine.entityregistry.xml` | not shipped; stand-ins are in `tools/editor/` |

Switches used: `-noperforce -quickstartup -silentbloomberg -disablebloomberg -disablebloombergassert -nosound
-nocrashreporterwindow -nostats`. An assert about `m_connected` (Ubisoft's asset server) can be answered No.

## Source data or compiled data

The editor expects the studio's source files, and the prototype has only the compiled ones. The engine can use either, by
settings the editor fixes to "source":

| Setting | Effect when changed |
|---|---|
| `SEngineParameters::useBigFile` (x64 offset 69) | archives mount; `fastinitdata.bin` replaces the shaders' `.meta.xml`. That file is opened by hash, so only an archive can supply it |
| `SEngineParameters::loadTemplates` (6D) | `generated/nomadobjecttemplates.fcb` is read |
| `CNomadDb::ms_binaryMode` (`= !prodEditorMode`) | `generated/databases/*.ndb` instead of `databases/*.lib.xml` |

The editor also replaces two engine objects while starting, and loses what they hold: `CFileManager` (the archives mounted so
far) and `CNomadObjectTemplateManager` (the templates).

`tools/editor/patch_copies.py` makes patched copies with these settings, those two repairs, and a few guards, each with its
reason. One is about the store: `COnlineServicesManager::GetUlcKeys` asks Uplay whether product 1163 is owned, through a
pointer that is empty because the editor never starts Uplay. The copy takes the answer as no, so nothing is unlocked.
