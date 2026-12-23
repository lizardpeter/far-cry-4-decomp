# Enhanced build: roadmap

The enhanced build is the faithful code plus deliberate changes in `enhanced/`, loaded as a drop-in DLL
([enhanced-build.md](enhanced-build.md)). A feature starts once its prerequisites below are `matches`. The feature set follows the Black Ops II project's.

| Feature | What it means here | Decompile first |
|---|---|---|
| Raw input (P0006 is the first step) | Mouse and keyboard from `WM_INPUT` on their own thread, summed as 64-bit counts. No acceleration, smoothing or rounding, no fallback to the cursor. Replaces `HID::DirectInputMouse` and `HID::DirectInputKeyboard`. | `HID::DirectInput*`, the input manager and mapper |
| High DPI and polling rates | 8 kHz mice and any DPI: no lost or clamped counts, bounded cost per report, sensitivity at full float precision | the same, and the path from mouse axis to view angles |
| Precise key timing | Presses and releases keep their time stamps, so a tap shorter than a frame still counts | input mapper, actions |
| Late latch | View angles resampled from the newest mouse counts just before the frame is recorded, then in the constant buffer just before submission | camera, view matrices, constant buffer updates, frame order |
| Low latency | Flip-model swap chain, tearing allowed, one queued frame, a waitable swap chain; no blocking where the original waits for the GPU | swap chain, present, window modes, the render thread's queue |
| Reflex | Sleep and markers around simulation, submit and present | frame loop, present |
| Frame pacing | Uncapped, or capped by a precise timer; QueryPerformanceCounter throughout | frame loop, timers |
| Frame-rate independence | Simulation, smoothing and animation that give the same result at any rate; each case is a row in `records/bugs.tsv` | the code each row names |
| Vulkan | A native Vulkan renderer behind the engine's own device interface (`Device3D`), no translation layer | `CRenderDeviceD3D11`, state cache, resources, shader files, the frame graph |
| Display | Native resolution and refresh rate, exclusive full screen, borderless, field of view | window and settings code |
| Fixes | Every row of `records/bugs.tsv` marked `planned` | the function it names |

Uplay, Steam and other ownership checks are removed by the enhanced build (`P0003`–`P0005`): no client or store file is
needed, and the shipped Uplay loader's entry points are never called.
