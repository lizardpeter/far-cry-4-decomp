# Threads, jobs and waits

What the PC prototype runs its work on, read from its code. "Worker *n*" is the job system's thread for logical processor
*n*. Priorities are Win32's.

## In short

- One worker for each logical processor, each tied to its own. The game loop always runs on worker 0 and the renderer on
  worker 2. The process's main thread only waits.
- **32 or more logical processors crash the game at start-up**, in two places (both confirmed in the emulator):
  - On any but an AMD processor `Private::CPUCount` (180001520) walks the processors with a 32-bit mask that wraps round
    instead of ending, and writes over the stack. It doesn't walk if the process has an affinity mask of its own.
  - `HardwareInfo::BuildStructure` (181CF1E90) has 32 entries and no room for the GPU's. `-threadcount=16` avoids this one.
- **Only the first 16 workers get tasks**: affinity and priority are packed as 2 bits for each of 16 workers.
- Every wait is an event, a `Sleep`, or a loop around `SwitchToThread`. The game never raises the timer
  resolution (`timeBeginPeriod` isn't imported), so `Sleep(1)` can take up to 15.6 ms.

## Command line

| Option | Effect | Read by |
|---|---|---|
| `-threadcount=N` | reserves all but N logical processors and makes N the least number of workers | 180075030 |
| `-cpuaffinities=off` | workers aren't tied to a processor | 180075030 |
| `-affinity=N` | process affinity mask, a decimal `int`, set after the workers exist | 1819A8730 |

## Workers (Shears, Gear's job system)

`Control` (181CFF030) builds `HardwareInfo`, then `Executor` (181CF6D00), which starts the workers.

- **Count.** `GetSystemInfo`'s processors, 32 at most, less `SHEARS_RESERVED_THREADS_COUNT` (0), at least
  `SHEARS_MINIMUM_THREADS_COUNT` (1).
- **Core and thread.** If CPUID says "hyper-threading" the count is halved and each core gets two consecutive processors.
  Every multi-core processor sets that bit, so 4 cores without SMT are taken for 2 cores with it.
- **Affinity.** `1 << processor`, a hard mask. Before that the constructor sets the *process* mask to the system's, which
  undoes a mask the player or a tool had set.
- **Priority.** 0 for all (`SHEARS_THREAD_PRIORITY`, `SHEARS_FASTTHREAD_PRIORITY`). Stack 128 KB, and 64 KB for each of
  its extra fibers.
- **Names** in a debugger: `Core_c - Thread t`.

### Task types

`CThread::InitPrionities` (18005FA30) decides where each kind of task may run. Priority 0 goes first.

| # | Type | Workers | Priority | What |
|---:|---|---|---:|---|
| 0 | EngineTask | 0 | 1 | every phase of the game loop, messages and input included |
| 1 | RenderTask | core 1, thread 0 (worker 2); thread 1 of core 0 if there is one core | 1 | `CSceneRenderer::RenderLooped_Threaded`, which never returns, so it owns the worker |
| 2 | PhysicTask | 0 | 1 | `UpdateEngPhys` |
| 3 | AITask | core 2, thread 0 (worker 4); 0 with fewer than 3 cores | 1 | `UpdateEngAI`, virtual textures |
| 4 | EngineMTTask | all | 1 | |
| 5 | RenderJobs | all but 0 | 1 | visibility, occlusion, batches, instance data, particles' vertices, ocean |
| 6 | HPRenderJobs | all but 0 | 0 | |
| 7 | EngineJobs | all | 1 | animation, particles, physics, boids, navigation mesh |
| 8 | (new, unnamed) | all but EngineTask's and RenderTask's | 2 | tree renderer's background work |

`CXGame::Run` (181480740) schedules a frame as 13 tasks: messages, `PreUpdateEngine`, three steps before physics, physics
together with AI, three steps after it, `PostUpdateEngine`, `CEngine::Render`, `PostRenderEngine`. A sync point stands
between any two but physics and AI, so the frame is one chain, and all of it but AI is on worker 0.

### Queues

- A `Workload` belongs to one task type and is a lock-free queue of work units. Scheduling registers it with every worker
  its type allows, then `Executor::WakeUpWorkingForce` (181CD16E0) signals each of those that sleeps, however few tasks
  there are.
- A worker takes the first unit of its most important workload (`GetNextWorkUnit`, 181CFB640). It frees finished units too,
  except workers 0 and 1 ("fast threads"), which do so only when idle.
- With nothing to do it looks again 100 times (500 for workers 0 and 1), without a pause instruction, then sleeps on its
  event (`InternalRun`, 181D02BA0).
- `LTSync` is a group of tasks to wait for: at most 65,535 running and 32,767 in the backlog.
  `ShearsSafeSchedule` (18004C5E0) spins on `SwitchToThread` when 32,767 are pending.
- `LTSync::WaitTasksDone` (181CFD960) blocks the worker on an event. It doesn't run other tasks meanwhile, unless the
  caller asks for a fiber wait; `CJobListSync` takes that choice from `CEngineServices`.

`CScheduler` (mtask.cpp), an older thread pool with three priorities, is left only for the shader compiler of the tools.

## Other threads

Affinity is the process's mask cut to 32 bits, unless said otherwise.

| Thread | Priority | Stack | Runs | Waits by |
|---|---:|---:|---|---|
| process main | 0 | exe's | `InitDuniaEngine`, then waits in `CXGame::Run` | event |
| `StreamingThread` | 2 | 16 KB | `StreamingDevice` (180076B20): reads, in order of priority | `Sleep(2)` when idle or paused |
| `StreamingDecomp` | 0 | 64 KB | `StreamingDecompression` | semaphore |
| `StormNetworkThread` | 1 | 64 KB | `CStormCore`; affinity left alone | event, 70 ms at most |
| Storm's own network and voice threads | | 32 KB (voice) | peer to peer, voice chat | event; voice also `Sleep(0)` |
| `LoadingScreen` | 0 | 32 KB | draws while a world loads | event, 1 ms |
| save game load, save, move | 0 | 256 KB | one thread for each operation | |
| `LoggerImpl` | | | online services' log | event |
| `CCommandManagerThread` | 0 | 16 KB | remote console on TCP | `Sleep(10)` |
| `CTCPLayerThread` | 0 | 16 KB | TCP server, when started | `Sleep(10)` |
| `CMobileEventPollingThread` | -1 | | companion app | event, 1 s |
| Dare audio renderer | **15** | 64 KB | mixing | |
| Dare command executer | 1 | 64 KB | sound commands | |
| Dare sound propagation | 0 | 32 KB | occlusion of sounds | |
| libpad device and command | **15** | default | DualShock 4 over HID | `ReadFile`, then `Sleep(2)` after every report |
| Havok job pool | default | | as many as configured, 11 at most; ideal processor only | semaphore |
| Rendez-Vous, Ubiservices, cURL | default | default | online services | events; Rendez-Vous also `Sleep(50)` |

Motion, the cloth library, is told to make no threads (`moSetMaxWorkerThreadsCount(0)`). Bink, DirectInput, XAudio2 and
the graphics driver add their own.

## Locks and memory

- `CCritSection` is a `CRITICAL_SECTION` with a spin count of 0: a thread that meets a held lock goes to the kernel at once.
  Gear's own default would be 4,096.
- `Gear::SpinLock` (181CE0210) never sleeps. One waiter hammers the lock without a pause; two or more call
  `SwitchToThread` in a loop. If its holder loses its processor, waiters burn theirs, and hard affinity makes that likelier.
- `CLockFreeQueueWord::PushBack` tries a full queue 101 times, then `Sleep(0)`.
- **Small blocks**, up to 256 bytes, come from lock-free lists in 64 KB pages, out of a 256 MB range. A page that becomes
  empty is kept, one for each of the 16 sizes; the next one is given back to Windows, and taken again when needed. Both go
  through one lock, with `VirtualAlloc` called while it's held.
- **Everything larger** goes through one dlmalloc behind one lock, whichever thread asks.
- **Frame heaps.** `CMemMng::NewFrame` empties the calling thread's heap. Only the game loop (`CXGame::PreUpdateEngine`)
  and the renderer (`CSceneRenderer::Render_Threaded`) call it, so only workers 0 and 2 have one. It grows or shrinks by
  8 KB a frame; what doesn't fit comes from the main heap.

## What it means

**Latency.** Messages, input, simulation and the draw calls' preparation are one chain on worker 0, tied to logical
processor 0, where Windows also handles many interrupts, at normal priority. Each phase is a task of its own, and each sync
point is a chance to be descheduled. A wait for jobs blocks the worker rather than helping. Sleeps meant to be 1 or 2 ms
round up to the timer's tick.

**Modern processors.** Beyond 16 logical processors the added workers never get work; with 32 or more the game doesn't start.
Hybrid processors get workers on efficiency cores with an equal share, and a job group is as slow as its slowest member.
Processor groups aren't known, so 64 is the most the game sees.

**For the enhanced build**

1. `CPUCount` and `HardwareInfo`: size the arrays for the machine, count real cores with `GetLogicalProcessorInformationEx`,
   and leave the process's mask alone.
2. `TaskPrionity`: 16 workers are enough for this game, so make no more than that rather than widening it. Prefer
   performance cores and one worker for each core.
3. Affinity: none or an ideal processor. Put the game loop and the renderer on performance cores, away from processor 0,
   at a raised priority or through MMCSS.
4. Waits: a high-resolution waitable timer for pacing, events for the streaming thread, a pause instruction and then a
   kernel wait in `SpinLock`.
5. Let a worker that waits for jobs run them.
6. Memory: a spin count on the hot locks, and more than one empty page kept for each size.
