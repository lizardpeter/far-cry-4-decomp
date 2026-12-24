# The frame loop

PC prototype. Reconstructed: `src/code/crygame/crygame.cpp`, `src/code/engine/engine.cpp`,
`src/code/engineservices/timer/`, `src/code/platforms/windows/fclaunch/main.cpp`, `.../renderer/gputiming.cpp`,
`src/code/graphicsrenderer/renderer/scenerendererfacade.cpp`,
`src/code/physics/private/physworldimpl.cpp`. What is marked (read) comes from the disassembly only.

## Threads

Work runs as tasks on Gear's scheduler, Shears. `Nomad::CThread::InitPrionities` (18005FA30, read) ties each task type to
workers:

| Task type | Worker |
|---|---|
| Engine (0), Physics (2) | 0 |
| Render (1) | 1, with two workers or more |
| AI (3) | 2 with three or more, otherwise 0 |
| Render jobs (5, 6) | any but 0; type 6 at another priority |
| Engine jobs (4, 7) | any |

The thread that started the program only schedules a frame's tasks and waits for them. The window is created on worker 0
(`CreateWindowObject::Execute` 1819A48C0), so its messages arrive there. "Engine thread" below is worker 0, "render thread"
the render task on worker 1.

## Order of a frame

`CXGame::Run` (181480740) schedules these, each after the one before is done. `CXGame::Update` (181481080) does the same on
the calling thread, without the message pump.

| Step | Address | What |
|---|---|---|
| 1 | 18143B650 | `SimpleProcessMessages`: all waiting window messages, `PumpSystemMessagesNative` 18083C500 → `WndProc` 1819A79B0 |
| 2 | 181479C70 | `PreUpdateEngine`: `CGame::Update` 180D920A0, save games, online managers, the update flags. Uses the **last** frame's time |
| 3 | 180859260 | `UpdatePrePhys_Step1`: `CPhysWorld::StartOfFrame`, `CBudgetTimer::Reset`, `CWorld::Update` (streaming), then `CEngineServices::Update` 1800E7040: **clock** `CTimer::Update` 1800E4370, **input poll** `CInput::Update` 180099FD0, scripts, file requests. Then `CTerminalManager::Update` 180801DF0 (input to actions), game mode, UI, sequences, texture streaming |
| 4 | 18083CBF0 | `UpdatePrePhys_Entity`: entities, before physics |
| 5 | 18083CC40 | `UpdatePrePhys_Step2`: sound occlusion, explosions, Domino scripts, `IAIEngine::PreUpdate` |
| 6 | 18083FBB0, 18083CD90 | `UpdatePhys` on worker 0 and `UpdateAI` on worker 2, side by side |
| 7 | 1808504C0 | `UpdatePostPhys_Step1`: physics results, triggers |
| 8 | 18083CE00 | `UpdatePostPhys_Entity`: entities after physics, **the camera among them** (`CCameraComponent::Update` 18067B500 writes `CSceneCamera`) |
| 9 | 18084D030 | `UpdatePostPhys_Step2`: `C3DEngine::Update` 18040AD80 (times and vsync for the renderer), sound, network, particles |
| 10 | 181479EE0 | `PostUpdateEngine`: post effects, video, lights |
| 11 | 18083BF40 | `CEngine::Render` → `CSceneRenderer::SynchronizeAndRender` 18034A3F0, below |
| 12 | 18143B550 | `PostRenderEngine`: empty profiler calls |

Steps 4, 6 and 8 and parts of the others depend on `EEngineUpdateFlags` (`include/code/engine/engine.h`). A paused game
runs with 5E53: no physics, AI, entities or scripts.

### Hand-over to the render thread (read)

`SynchronizeAndRender`, on the engine thread:

1. `SAR_Prepare` 18034A230 waits until the render thread has finished the last frame (`WaitForRenderLoopCompletion` 18031D600).
2. `SAR_DoSynchRender` 180349E40 copies the scene (`CSceneObjectManager::Synchronize`: the game's objects are "originals",
   the render thread reads the copies) and the command queues, then schedules the render task.
3. It waits for the GPU (`WaitForGpuSynchEvent` 1803C4CA0) and sleeps (`SynchMainToTargetNextGpuFrame` 1803C4D00).
4. `SAR_Finish` 18034A2D0 computes the frame rate statistics. The next frame begins.

So the engine works on frame N+1 while the render thread records frame N, and the GPU draws N-1 or older.

The render task, `RenderLooped_Threaded` 18030B4C0 → `Render_Threaded` 1802FE740: `CGPUTiming::OnBeginFrame` 1803EBC10 (waits
for the GPU), command queues, `CFrameRendererMain::RenderAllActiveViewport` 1802BC320, which records, submits and at
its end calls `CFrameRendererMain::Flip` 1802860E0 → `CRenderDeviceD3D11::Flip` 18018F100 → `IDXGISwapChain::Present(interval, 0)`.

The interval is `VSync * RefreshRate` from the render configuration, or `C3DEngine::m_vSyncOverride` when that isn't
negative (`SetVSyncOverride` 1803C3780; cinematics and scripts use it). `SceneRendererFacade::GetVSynchFrameRate` 18030B6A0 is
the seconds of a refresh, 1/30 without a renderer; only the in-game editor asks for it.

## Time

- `CTimer::m_pfnUpdate` is `GetPerformanceCounterTime` 1800E0F50: seconds since `Init` as a **float**. `GetMMTime` 1800E0F10
  is the fallback, and broken.
- `CTimer::Update` takes the difference to the last frame. If it is 0 it sleeps 1 ms and looks again.
- Clamp: 0.1 s (`m_maxDeltaTime`). With catch-up on (cinematics), what was cut off is added to later frames, 10 s at most.
  Getting the focus back drops it.
- Scale: `m_slowmoFactor`.

| Member | Value | Used by |
|---|---|---|
| `m_FrameTime` 48 | clamped, scaled | `GetFrameSysTime`; `GetFrameGameTime` gives 0 while paused |
| `m_FrameTimeNoSlowmo` 50 | clamped | UI, input |
| `m_realFrameTime` A0 | scaled, **not** clamped | `m_syncedGameTime` |
| `m_CurrentTimeNoPauseTime` 38 | sum of 48 | `CTimeAbsolute`, `CLifeTimer`, as float |

Physics (`CPhysWorldImpl::TimeStep` 1804A2710) gathers frame time and takes steps of 1/60 s, 12 at most. With less than
that gathered it cuts the step by a quarter until it fits, down to 2.5 ms, so the step size follows the frame rate.

## Every wait

| Where | Who waits | For |
|---|---|---|
| `LTSync::WaitTasksDone` in `Run` | starting thread | the frame's tasks |
| `CTimer::Update` 1800E44A0 | engine | `Sleep(1)` until the clock moves |
| `WaitForRenderLoopCompletion` 18031D600 | engine | the render thread's last frame |
| `WaitForGpuSynchEvent` 1803C4CA0 | engine | the render thread's `OnBeginFrame` |
| `SynchMainToTargetNextGpuFrame` 1803C4D00 | engine | `Sleep` of the expected surplus: the larger of the average GPU frame time and the last render work, less the engine's own work, less 2 ms; none below 3 ms, 78 ms at most |
| `NetworkThread_WaitForDoneEvent` 1805687F0 | engine | the network thread, step 9 |
| `CGPUTiming::OnBeginFrame` 1803EBC10 | render | an event query, `GPUMaxBufferedFrames` (8 at most) back, spinning with `Sleep(0)`. With 0 it doesn't wait |
| `Present` | render | vsync, or the driver's queue |
| `SetDeviceAccessFallback` 180177A40, `Flip` | either | the device lock, spinning. The engine side is `BlockRenderThread` 1802FB130, while loading |

There is no other frame limiter. The one in `CTimer` (`LockFrameRate` 1800DFBB0) can't run in this build. The program itself
never sets the timer resolution, so a `Sleep` can last up to 15.6 ms.

## Where the enhanced build hooks in

The clock, the frame limiter and the physics step are done: [frame-rate.md](frame-rate.md).

| Feature | Place |
|---|---|
| Frame limiter, start of the frame | Done (P0031): first thing in `CTimer::Update`, step 3, just before the clock and the input poll. Reflex's sleep belongs there too |
| Clock | Done (P0030): `CTimer::Update`, 64-bit counter differences; the clamp and scale as before |
| Raw input | Counts gathered on their own thread, taken in `CInput::Update` in step 3 |
| Late latch, first | `SAR_DoSynchRender` 180349E40, just before `CSceneObjectManager::Synchronize`: turn the `CSceneCamera` originals by the counts that came since step 3. The game keeps the angles of step 3 and gets those counts next frame |
| Late latch, second | Render thread, after recording and before submission: the view constants of the main viewport, from a buffer written last. Culling and shadows keep the first latch's camera |
| Reflex markers | Simulation start: step 1. Input sample: `CInput::Update`. Simulation end: before `SAR_Prepare`. Render submit start and end: the start of `RenderAllActiveViewport` and its call of `Flip`. Present start and end: around `Present` in 18018F100. The frame number is taken in step 1 and travels with the synchronized scene, because the two threads are a frame apart |
| Waitable swap chain | In place of the event query in `OnBeginFrame`. `WaitForGpuSynchEvent` then has nothing to wait for |
| Physics | Done (P0032): steps of exactly the frame time |

Defects found on the way are rows in `records/bugs.tsv`.
