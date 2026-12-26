# Where the game keeps its files

Everything is in one folder, `Saved` in the game's own (P0133). Nothing is written to Documents, AppData or the registry.

```
<game>/
  bin/                     the exe and the DLLs
  Saved/
    <player>/GamerProfile.xml    options and controls
    <player>/Saves/              the campaign's saves (P0005)
    fc4_enhanced.ini             the enhanced build's settings, and the language picked in the menu
    fc4_enhanced.log             of the last start
    fc4_online.ini               server, name and password for online play
    fc4_command.txt              commands for testing
    fc4_vulkan_*.bin             what the Vulkan renderer has learned
```

`EnhancedFolder()` (`enhanced/runtime/runtime.cpp`) is that folder; new code that keeps something uses it. If the DLLs aren't in a
folder named `bin`, `Saved` is next to them. The folder can be copied to another PC, or deleted to start afresh.

| What the original does | Now |
|---|---|
| `CNomadPath::ResetWithPath_Native` (180078C30) asks Windows for Documents and `AppData\Local`; the engine's `%MYDOCS%` and `%APPDATA%` are these | both are `Saved` |
| `InitDuniaEngine` adds `My Games\Far Cry 4\<player>\` | only `<player>\` is added |
| `NomadSaveUILaguage` (180075A50) writes the language to the installer's key in `HKCU\SOFTWARE`, if there is one | `[game] language=` in `fc4_enhanced.ini`. The key is still read, for the edition and the first language |
| The campaign's saves go to Uplay | files, where Uplay is replaced |

**From an earlier version.** The settings, the log and the Vulkan files next to the DLLs are moved into `Saved` at the first start. What is in
`Documents\My Games\Far Cry 4\<player>` isn't touched, because an installed Far Cry 4 uses the same folder: to keep it, copy
`<player>` into `Saved`.

**If Windows doesn't let the game write there**, as in `Program Files`, the game says so at the start and plays on without saving. There
is no second place it falls back to.

**Not ours**: the graphics driver keeps its own shader cache where it wants, and Uplay or Steam, if they are used, their own files.

Checked in play under Wine: from the start to the main menu, a list of all files on the disk and all registry keys that changed had only
`Saved`, and Wine's and the graphics driver's own. Tests: `tests/enhanced/test_saved.py`, `tests/enhanced/native/saves_test.cpp`.
