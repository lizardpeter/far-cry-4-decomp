# Entities

PC prototype. Reconstructed: `src/code/engineservices/entity/`, `src/code/engine/entity/`, `src/code/engine/idgenerator.cpp`,
`src/code/crygame/entity/`, and the getters in `src/code/engine/terminal/`. What is marked (read) comes from the disassembly
only. The scene for tests is `tests/differential/entity_scene.py`.

## The classes

| Class | Size | What |
|---|---|---|
| `CNomadObject` | 8 | a class with a name, a script tag and registered properties; `GetHierarchyInfo` lists the IDs (CRC-32 of the name) of the class and all above it, root first |
| `CBaseEntity` | 20 | an ID (8), a name (10) and a handle to itself (18) |
| `CEntity` | C0 | world matrix (20), flags (60), sector (64), component lookup (68), binding component (70), local box (78), resources (90), components (98), archetype (A8), event clients (B0), hierarchy level (B9), awake counter (BA) |
| `CEntityComponent` | 18 | a handle to its entity (8), dynamic and injected flags and the two update flags (10) |
| `CBindingComponent` | 100 | parent (30), children (48), local matrix (A0); without one an entity has no parent and no children |

`DynamicCast<T>` compares one ID, at T's level of the object's hierarchy.

## IDs and handles

`CEntityIDGenerator::GetNewId` (18083BFB0):

| Bits | |
|---|---|
| 63 | set: made while the game ran. Placed entities have the editor's IDs, with it clear |
| 31–62 | the time, in seconds |
| 8–30 | a counter. It isn't masked: past 2^23 it runs into the time |
| 0–7 | the network peer, 0 without one |

All ones is no ID. Below 2^32 is temporary (`IsTemporary` 18083C030).

A `TEntityHandle` points to a `CEntityProxy` (28 bytes: ID, reference count, entity, next proxy of the same ID, garbage flag).
The proxies are found through a static map by ID (`GetEntityProxy` in `entityproxy.cpp`).

- The entity in it is null while that isn't loaded, and is filled in when an entity with the ID appears. So a handle outlives
  its entity, and must be looked at (`GetPtr`) each time it is used.
- The garbage flag is set, and the entity still there, between removal and deletion.
- The reference count isn't atomic. Handles are for the engine thread.

`CEntitySystem::GetGenericEntity` (18070B6D0) looks in the map of the class asked for, then in the map of every class derived
from it. Asking for `CEntity` with an ID that isn't there goes through all classes.

## A life

| Step | Address | What |
|---|---|---|
| `SpawnGenericEntity` | 180721740 | new ID if none is given, object from the class's pool, proxy, entry in the map of its class; sinks: `OnSpawn` |
| `AddComponent` | 180709BA0 | into the first empty slot, or at the end. `AddAndInitComponent` 180709C80 also calls `SetEntity` and `Init`, and `Finalize` if the entity is loaded |
| `Initialize` | 180709980 | each component: `ApplyDefaultUpdateFlag`, `OnSpawn`; sinks: `OnInitialize`. From here on `GetComponent` uses the lookup |
| `FinalizeLoad` | 180709AC0 | when its resources are there. All components' `FinalizeLoad`, then all `Finalize`; sinks: `OnFinalize`; hierarchy level; then into the update lists, and sinks: `OnReady` |
| `UnloadAsynchData` | 180709AF0 | the way back: sinks: `OnUnload`, components, out of the lists |
| `RemoveGenericEntity` | 180722D70 | during an update only queued. Otherwise `UnregisterGenericEntity` 180721CA0 (marks proxies and entity as garbage, sinks: `OnRemove`, unbinds, `ShutDown`; the map's entry becomes empty) and `CondemnEntity` 18070B960 |
| `DestroyCondemnedEntities` | 180722180 | once a frame: deletes the dead while the time budget lasts, at least a tenth of them, that being 20 at most. The components go last to first, back into their pools |

`InternalInitStep1` and `InternalFinalizeStep1` may run on the loading fiber and give way between components
(`CheckTimerFromFiber`). Until the second is done, `IsLoaded` is true on that fiber only.

Sinks (`IEntitySystemSink`) are called by priority, lowest first, and only for the functions they override. `SetSink` and
`RemoveSink` during a call take effect when no call is going on; `SetSink` always waits for the next one.

## Components

`GetComponent` (1807173C0) returns the first component that is of the class or derived from it. Entities whose components have
the same classes in the same order share a `CEntityComponentLookUp`: a cache of eight, then a sorted table. It also holds the
table of which component takes which event, for `CEntity::OnEvent` (180717480). Adding or removing a component drops it.

`RemoveComponent` (180710E20) leaves a null in the list. A component that has update flags isn't deleted until the step's
updates are done (`NotifyUpdaterCompletion` 1807120A0), unless the caller says otherwise.

## Place and hierarchy

The matrix is in world space. While an entity is bound, `SetPos`, `SetAngles` and `SetMatrix` take values in its parent's space.
A change calls `OnEntityMove` (180702DD0): a `CEntityMoveEvent` to its components and event clients, the sector, and 30 updates awake.
`Bind` (18071A5A0) is called on the **parent**. A logical binding ties the child to the parent's sector and doesn't move it.

The hierarchy level is 0 without a parent and otherwise the parent's plus one (`ComputeHierarchyLevel` 180702C90).

## The per-frame update

`CEntitySystem::Update` (180723F20) runs twice a frame, before physics (flag 1) and after it (flag 2): steps 4 and 8 of
[frame-loop.md](frame-loop.md).

1. Removals are put off (flag at C0 of the system).
2. `CFcxEntityUpdateManager::UpdatePrivate` (180EF7190) stores the frame time in `CEntitySystemUpdater::ms_deltaTime` (182D308E0),
   clears its event and starts level 0.
3. Each level runs its passes by priority, lowest first. Passes of the same priority may overlap; the next priority waits for them
   (`Schedule` 180EEF500, read). Then comes the next level (`OnCompletion` 180EF7010, read): **parents are done before children**.
4. After the last level (`OnCompletion` 180EF4A70, read): the event is set, objects that came or went during the step enter or leave the
   lists, and removed components are deleted.
5. The system waits for the jobs the updates have started, removes the entities queued in 1 and spawns what is to respawn.

A pass is one function for all objects of one class at one level (`CEntitySystemUpdater::Update` 180EEB950), called with the
frame time and the step's flag, **in the order of their addresses**, which can change from run to run.

There is no virtual `Update` in `CEntityComponent`. A class registers its function with the manager
(`RegisterNewTypeToUpdate` 180EF8A10), and `s_GetHierarchyInfoToUse` (180EEF810, read) names the base class whose list an object
belongs in. The priorities are in `s_InjectUpdaterConfiguration` (180EF4C60, read), all of them in single-thread mode except the
special passes. Some of them:

| Priority | Before physics | After physics |
|---|---|---|
| 10 | `CEntity` | `CEntity` |
| 20 | `CPhysComponent` | `CPhysComponent` |
| 39 | `CVehicle` | `CVehicle` |
| 62 | `CFCXPawn` | `CFCXPawn`, `CFCXGrappleComponentBase` |
| 63 | | **`CCameraComponent`** |
| 65–72 | `CAnimationComponent`, in several passes | the same |
| 80 | `CMountedWeapon`, `CEquipmentBase` | the same |
| 110–111 | | `CGraphicComponent` |
| 130 | `CBindingComponent` | `CBindingComponent` |

So at one level the camera is updated after the pawn and before the animation and the weapons.

### Who is in the lists

An entity's objects are registered when `IsOkToUpdate` (1806FCA60) holds: loaded, not garbage, not being removed, `m_shouldUpdate`,
and either not sleeping or awake. Being awake lasts for 30 calls of `CEntity::Update` (1806FCA20), so it is a number of **updates**,
not a time. `SetUpdateFlags` of the entity (1806FCAF0) and of a component change which of the two steps each takes part in.

Registering an object while a step runs is put off to the end of the step (`RegisterObject` 180EF2C30): it gets its first update in
the next step.

## Terminals

A `CTerminal` is a player's place: the entity played, a viewport, a `CTerminalCameraMonitor` and a `CInputController`.
`CTerminalManager::Update` (180801DF0) updates them in step 3, before any entity. `GetTerminalFocusedOnEntity` (180801D50) finds the one
that plays an entity; `CTerminalCameraMonitor::GetCamera` (180806570) gives the camera it looks through.

## Not reconstructed

`CEntitySystem::Init`, spawning from archetypes and the spawn and respawn queues; the searches by radius and frustum; registering the
properties of `CEntity` and `CEntityComponent`; the updaters' constructors, destructors, priorities and completion; `CTerminalImpl`.
