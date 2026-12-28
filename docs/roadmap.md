# Enhanced build: roadmap

The enhanced build is the faithful code plus deliberate changes in `enhanced/`, loaded as a drop-in DLL
([enhanced-build.md](enhanced-build.md)). A feature starts once its prerequisites below are `matches`. The feature set follows the Black Ops II project's.

"Built" means that it passes its tests in the emulator, on the original's own code around it. None of it has been seen in
play yet.

| Feature | What it means here | Decompile first | State |
|---|---|---|---|
| Raw input (P0006 is the first step) | Mouse and keyboard from `WM_INPUT` on their own thread, summed as 64-bit counts. No acceleration, smoothing or rounding, no fallback to the cursor. Replaces `HID::DirectInputMouse` and `HID::DirectInputKeyboard`. | `HID::DirectInput*`, the input manager and mapper | P0006, P0020: built ([input.md](input.md)) |
| High DPI and polling rates | 8 kHz mice and any DPI: no lost or clamped counts, bounded cost per report, sensitivity at full float precision | the same, and the path from mouse axis to view angles | P0006, P0010 to P0012: built ([sensitivity.md](sensitivity.md)) |
| Precise key timing | Presses and releases keep their time stamps, so a tap shorter than a frame still counts | input mapper, actions | P0020, P0158, P0160, P0162, P0164: built. Walking, sprinting, jumping and automatic fire go by the times, with keys, mouse buttons and pads ([input.md](input.md)); crouching and leaning still by frames |
| Late latch | View angles resampled from the newest mouse counts just before the frame is recorded, then in the constant buffer just before submission | camera, view matrices, constant buffer updates, frame order | P0050 to P0053: before the frame is recorded, built ([late-latch.md](late-latch.md)); before submission, designed |
| Low latency | Flip-model swap chain, tearing allowed, one queued frame, a waitable swap chain; no blocking where the original waits for the GPU | swap chain, present, window modes, the render thread's queue | P0040 to P0047: built ([presentation.md](presentation.md)) |
| Reflex | Sleep and markers around simulation, submit and present | frame loop, present | P0031, P0040 to P0045: built ([presentation.md](presentation.md)) |
| Frame pacing | Uncapped, or capped by a precise timer; QueryPerformanceCounter throughout | frame loop, timers | P0030, P0031: built ([frame-rate.md](frame-rate.md)) |
| Frame-rate independence | Simulation, smoothing and animation that give the same result at any rate; each case is a row in `records/bugs.tsv` | the code each row names | P0032 to P0037, P0100, P0101, P0158 to P0166: movement, firing, states and smoothing; what is left is small: B0166, B0102 |
| Fixed tick | The whole game updated 120 times a second at any frame rate, drawn in between; `tick_rate=0` for once a frame | `CXGame::Run`, the scene's hand-over | P0167 to P0170: built ([fixed-tick.md](fixed-tick.md)); lights, particles and the HUD aren't blended |
| Vulkan | A native Vulkan renderer behind the engine's own device interface (`Device3D`), no translation layer | `CRenderDeviceD3D11`, state cache, resources, shader files, the frame graph | P0070 to P0076, `renderer=1`: draws test scenes through the engine's functions; no frame of the game yet ([vulkan.md](vulkan.md)) |
| Display | Native resolution and refresh rate, exclusive full screen, borderless, field of view | window and settings code | P0040 to P0047, P0080 to P0082: built ([fov.md](fov.md)) |
| Own server | Accounts and private matches on a server of ours instead of Ubisoft's; no Uplay or Steam sign-in is imitated | RendezVous client | P0090 to P0096, `server/`: a two-player match from Quick Play to the result, between two homes without a VPN ([online.md](online.md)); invitations, co-op joining and statistics are missing |
| Sound and voice | WASAPI for everything, voice chat in Opus at 48 kHz | the sound library's device, Storm's voice factory | P0130, P0131: built ([audio.md](audio.md)) |
| Jobs and memory | Any processor, job queues without spinning, locks and heaps that scale | `Gear::Shears`, the allocators | P0060 to P0069: built ([threads.md](threads.md)) |
| Fixes | Every row of `records/bugs.tsv` marked `planned` | the function it names | ongoing |

Uplay, Steam and other ownership checks are removed by the enhanced build (`P0003`–`P0005`): no client or store file is
needed, and the shipped Uplay loader's entry points are never called.
