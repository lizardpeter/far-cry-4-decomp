"""code/engine/entity/entitysystem.cpp and code/engine/idgenerator.cpp: spawning, finding and removing entities"""
import random
import struct

import entity_scene as es
from entity_scene import ENTITY_CLASS, FAKES, INVALID, READY, by_value, crc, scene
from spies import spy

rng = random.Random(3)
CASES = []
SYS = "@CEntitySystem@@"
H = "V?$TEntityHandle@VCBaseEntity@@@@"
E = "V?$TEntityHandle@VCEntity@@@@"
SECTOR_CLASS = ENTITY_CLASS + ("CSectorEntity",)
BASE_CLASS = ENTITY_CLASS[:2] + ("CFolderEntity",)
CLASSES = {"CEntity": ENTITY_CLASS, "CSectorEntity": SECTOR_CLASS, "CFolderEntity": BASE_CLASS}
FLAG = "?ComputeFlag@IEntitySystemSink@@QEAA?AW4SinkFlag@1@XZ"
IDS = es.VT.table("ids", {1: ("p", lambda r: (r.write(r.arg(1), struct.pack("<Q", 2**63 + 0x4242)), r.arg(1))[1])})


def on_sink(slot):
    """A sink's function: logs the entity it is told of, which is passed by reference, and changes the list as it goes."""
    def fake(r):
        r.m.calls.append((f"sink[{slot}]", r.m.canon(r.arg(0)),
                          (r.arg(1), r.arg(2)) if slot == 2 else r.m.canon(r.m.u64(r.arg(1)))))
    return fake


SINK_FAKES = {struct.unpack_from("<Q", es.SINK, 8 * i)[0]: on_sink(i) for i in range(1, 8)}
FAKES = FAKES | es.VT.fakes | SINK_FAKES | {FLAG: spy(FLAG, "p", lambda r: r.read(r.arg(0) + 0xC, 1)[0])}


def case(name, ret, build, seeds=40, fakes=None, **kw):
    CASES.append({"name": name, "ret": ret, "inputs": scene(build, seeds, rng), "fakes": FAKES | (fakes or {})} | kw)


def sinks(s, r, n=3):
    out = []
    for _ in range(r.randrange(n + 1)):
        x = s.sink(r.randrange(4))
        s.w.u8(x + 0xC, r.randrange(128))
        out.append(x)
    return out


def world(s, r, **kw):
    """Entities of up to three classes, some whose entry is empty, and sinks, some of them waiting to be added or removed."""
    entities, all_ids = {}, []
    for c in r.sample(sorted(CLASSES), r.randrange(4)):
        entities[c] = {}
        for _ in range(r.randrange(5)):
            i = r.randrange(1, 2**64 - 1)
            if r.random() < 0.2:
                entities[c][i] = s.invalid if r.random() < 0.5 else s.proxy(i, 0)
            else:
                f = READY | (es.GARBAGE if r.random() < 0.15 else 0) | (es.ALWAYS if r.random() < 0.3 else 0)
                f |= r.choice([0, 0, es.SERIALIZING, es.INITIALIZING, es.ONFIBER])
                e = s.entity(i, flags=f, classes=CLASSES[c], refs=2, components=[{}, {"updates": 1}][:r.randrange(3)])
                s.w.u16(s.w.m.u64(e + 0x90) + 0x24, r.randrange(3))
                if r.random() < 0.4:
                    s.binding(e)
                entities[c][i] = s.handle(e)
            all_ids.append((c, i))
    listed = sorted(sinks(s, r), key=lambda x: s.w.m.u64(x + 8) & 0xFFFFFFFF)
    late = [(1, x) for x in sinks(s, r, 2)] + [(0, x) for x in listed if r.random() < 0.3] if r.random() < 0.5 else []
    r.shuffle(late)
    kw = {"iterating": r.choice([0, 0, 0, 1])} | kw
    s.set_system(entities, {}, {}, sinks=[(x, s.w.m.u64(x + 8) >> 32 & 0xFF) for x in listed], delayed=late, **kw)
    s.w.u64(s.system + 8, s.w.alloc(s.vt(IDS) + bytes(8)))
    s.entities = entities
    return all_ids


def pick(s, r, ids):
    """(class name, ID) of one, or of none."""
    return r.choice(ids) if ids and r.random() < 0.8 else ("CEntity", r.choice([INVALID, 5]))


def entity_pools(s, *made):
    s.w.write(s.system + 0x90, s.pools({c: s.entity(0, classes=CLASSES[c], proxy=False) for c in made}))


# --- sinks
SINK_ARG = "PEAUIEntitySystemSink@@@Z"


def with_sink(s, r, i):
    world(s, r)
    n = struct.unpack("<I", s.w.read(s.system + 0x30, 4))[0]
    late = struct.unpack("<I", s.w.read(s.system + 0x20, 4))[0]
    known = [s.w.m.u64(s.w.m.u64(s.system + 0x28) + 16 * k) for k in range(n)]
    known += [s.w.m.u64(s.w.m.u64(s.system + 0x18) + 16 * k + 8) for k in range(late)]
    new = s.sink(r.randrange(4))
    s.w.u8(new + 0xC, r.randrange(128))
    return [s.system, r.choice(known + [new] * 2 + [0] * (i % 5 == 0))]


not_null = lambda s, r, i: with_sink(s, r, 1)
case(f"?SetSink{SYS}QEAAX{SINK_ARG}", "void", with_sink)
case(f"?RemoveSink{SYS}QEAAX{SINK_ARG}", "void", with_sink, 60)
case(f"?PrivateSetSink{SYS}AEAAX{SINK_ARG}", "void", not_null)
case(f"?PrivateRemoveSink{SYS}AEAAX{SINK_ARG}", "void", not_null)
case(f"?StartSinkListIteration{SYS}AEAAXXZ", "void", lambda s, r, i: (world(s, r), [s.system])[1])
case(f"?StopSinkListIteration{SYS}AEAAXXZ", "void",
     lambda s, r, i: (world(s, r, iterating=r.choice([1, 1, 2])), [s.system])[1])


def told(s, r, i):
    world(s, r)
    return [s.system, s.by_value(s.handle(s.entity(7, refs=1)))]


for what in ("Initialize", "Finalize", "Ready", "Unload"):
    case(f"?OnEntity{what}{SYS}QEAAX{E}@Z", "void", told)


# --- finding
def find(s, r, i):
    ids = world(s, r)
    c, k = pick(s, r, ids)
    return [s.system, s.w.alloc(bytes(8)), s.w.alloc(struct.pack("<I", crc(r.choice([c, "CEntity", "CBaseEntity", "CEntity", "CDoor"])))),
            k]


case(f"?GetGenericEntity{SYS}QEAA?A{H}AEBVCStringID@@VEntityId@@@Z", "ptr", find, 150)
by_id = lambda s, r, i: (lambda ids: [s.system, pick(s, r, ids)[1]])(world(s, r))
case(f"?IsIDUsed{SYS}QEAA_NVEntityId@@@Z", "bool", by_id, 60)


def pending(s, r, i):
    world(s, r)
    for k, at in enumerate((0xD0, 0xF0)):  # the lists' second words: next
        head = at - 8
        nodes = [s.w.alloc(bytes(0x10) + struct.pack("<Q", s.w.alloc(struct.pack("<Q", 100 * k + n)))) for n in range(r.randrange(3))]
        ring = [s.system + head] + nodes
        for n, x in enumerate(ring):
            s.w.write(x, struct.pack("<QQ", ring[n - 1], ring[(n + 1) % len(ring)]))
    return [s.system, r.choice([0, 1, 100, 101, 7])]


case(f"?IsEntityPendingSpawn{SYS}QEBA_NVEntityId@@@Z", "bool", pending, 40)


# --- spawning
def spawn(s, r, i):
    world(s, r)
    entity_pools(s, *sorted(CLASSES))
    if r.random() < 0.2:
        s.w.write(s.system + 0x90, s.pools({"CEntity": 0}))
    return [s.system, s.w.alloc(bytes(8)), s.w.alloc(struct.pack("<I", crc(r.choice(sorted(CLASSES) + ["CDoor"])))),
            r.choice([INVALID, 0x1234567800000000 + i])]


case(f"?SpawnGenericEntity{SYS}QEAA?A{H}AEBVCStringID@@VEntityId@@@Z", "ptr", spawn, 80)


def loaded(s, r, garbage=True):
    """A loaded entity that is in the system."""
    world(s, r)
    have = [p for m in s.entities.values() for p in m.values() if s.w.m.u64(p + 0x10)]
    if not have:
        e = s.entity(0x77, refs=2)
        s.set_system({"CEntity": {0x77: s.handle(e)}}, {}, {}, sinks=[])
        have = [s.handle(e)]
    return r.choice(have)


def change_id(s, r, i):
    p = loaded(s, r)
    return [s.system, s.by_value(p), s.w.m.u64(p) if i % 6 == 0 else r.choice([5, 2**63 + 9])]


case(f"?ChangeGenericEntityID{SYS}QEAA_N{H}VEntityId@@@Z", "bool", change_id, 60)

# --- removing
FORCE = "?ForceFiberCompletion@CBudgetTimer@@QEAAX_N@Z"
PENDING_LISTS = f"?RemoveEntityFromPendingSpawnLists{SYS}QEAAXVEntityId@@@Z"
REMOVING = {FORCE: spy(FORCE, "pb"), PENDING_LISTS: spy(PENDING_LISTS, "pp")}
case(f"?UnregisterGenericEntity{SYS}AEAAX{H}@Z", "void", lambda s, r, i: [s.system, s.by_value(loaded(s, r))], 100, REMOVING)
case(f"?CondemnEntity{SYS}AEAAX{H}@Z", "void", lambda s, r, i: [s.system, s.by_value(loaded(s, r))], 10)


def remove(s, r, i):
    p = loaded(s, r)
    s.w.u8(s.system + 0xC0, i % 3 == 0)
    if i % 7 == 1:
        p = s.proxy(0x99, 0, 2)
    return [s.system, s.by_value(p)]


case(f"?RemoveGenericEntity{SYS}QEAAX{H}@Z", "void", remove, 100, REMOVING)
case(f"?RemoveGenericEntity{SYS}QEAAXVEntityId@@@Z", "void", by_id, 60, REMOVING)
case(f"?CleanUp{SYS}QEAAXXZ", "void", lambda s, r, i: (world(s, r), s.w.u8(s.system + 0xC0, i & 1), [s.system])[2], 50, REMOVING)


def queued(s, r, i):
    p = loaded(s, r)
    for m in s.entities.values() if s.entities else ():
        have = [x for x in m.values() if s.w.m.u64(x + 0x10)][:3]
        if have:
            for x in have:
                s.addref(x)
            s.w.write(s.system + 0x108, s.w.vector([struct.pack("<Q", x) for x in have]))
    return [s.system]


case(f"?ProcessRemoveEntityCalls{SYS}AEAAXXZ", "void", queued, 60, REMOVING)


def condemned(s, r, i, n=1, entries=True):
    """Dead entities, with their entries in the maps: empty, taken again by another of the same ID, or gone."""
    maps, dead = {c: {} for c in CLASSES}, []
    for _ in range(n):
        c = r.choice(sorted(CLASSES))
        e = s.entity(r.randrange(1, 2**63), classes=CLASSES[c], components=[{}] * r.randrange(3))
        k = s.w.m.u64(e + 8)
        kind = r.randrange(3)
        if kind:
            maps[c][k] = s.invalid if kind == 1 else s.handle(s.entity(k, classes=CLASSES[c], refs=1))
        dead.append(e)
    s.set_system(maps, {}, {}, dead=dead)
    entity_pools(s, *sorted(CLASSES)[:r.randrange(4)])
    s.w.write(s.system + 0xA8, s.w.vector([bytes(0x38)] * (i % 3)) if i % 3 else bytes(16))
    return dead


case(f"?Destroy{SYS}AEAAXPEAVCBaseEntity@@@Z", "void", lambda s, r, i: [s.system, condemned(s, r, i)[0]], 60)
ELAPSED = "?IsElapsed@CBudgetTimer@@QEBA_NXZ"


def elapsed(r):
    """No time left after some of them."""
    n = struct.unpack("<I", r.read(r.arg(0) + 0x20, 4))[0]
    r.write(r.arg(0) + 0x20, struct.pack("<I", max(n - 1, 0)))
    return n == 0


def cemetery(s, r, i):
    if i % 8 == 0:
        condemned(s, r, i, 0)
    else:
        condemned(s, r, i, r.choice([1, 3, 12, 25, 230 if i == 3 else 9]))
    s.w.u32(s.budget + 0x20, r.choice([0, 0, 2, 5, 1000]))
    return [s.system, i % 4 == 1]


SCOPE = {n: spy(n) for n in ("??0Scope@CBudgetTimer@@QEAA@XZ", "??1Scope@CBudgetTimer@@QEAA@XZ")}
case(f"?DestroyCondemnedEntities{SYS}QEAAX_N@Z", "void", cemetery, 40, {ELAPSED: elapsed} | SCOPE)


def removed_components(s, r, i):
    ARM = es.COMPONENT_CLASS + ("CArmComponent",)
    s.set_system({}, {"CArmComponent": 0} if i % 3 else {}, {},
                 pending=[s.component(r.choice([ARM, es.COMPONENT_CLASS])) for _ in range(i % 5)])
    return [s.system]


case(f"?NotifyUpdaterCompletion{SYS}QEAAXXZ", "void", removed_components, 15)

# --- the update
RESPAWN = f"?ProcessEntitiesToRespawn{SYS}QEAAXXZ"
WAIT = "?WaitTasksDone@LTSync@Shears@Gear@@QEAAGGKW4WaitOnFiberMode@123@@Z"


def update(s, r, i):
    queued(s, r, i)
    s.w.u8(s.system + 0xC0, i & 1)
    s.w.u32(s.services + 0xD0, i % 3)
    return [s.system, ("f", 1 / 30), i & 1]


def locked(inner):
    """Logs whether removing is put off, too."""
    def fake(r):
        r.m.calls.append(r.read(r.m.u64(r.m.vas[es.GLOBALS["system"]][0]) + 0xC0, 1))
        return inner(r)
    return fake


UPDATE_SLOT = struct.unpack_from("<Q", es.UPDATER, 8 * 7)[0]
case(f"?Update{SYS}QEAAXMW4EEntityUpdateStep@@@Z", "void", update, 20,
     REMOVING | {UPDATE_SLOT: locked(FAKES[UPDATE_SLOT]), WAIT: locked(spy(WAIT, "puuu")), RESPAWN: locked(spy(RESPAWN, "p"))})

# --- IDs
G = "@CEntityIDGenerator@@"
TIME = "?Get@Time@Gear@@YAKXZ"


def generator(w, counter, peer):
    return w.alloc(struct.pack("<QIB3x", 0, counter, peer))


CASES += [{"name": f"?GetNewId{G}UEAA?AVEntityId@@XZ", "ret": "ptr",
           "fakes": {TIME: lambda r: 0x5E0BE100},
           "inputs": [lambda w, c=c, p=p: [generator(w, c, p), w.alloc(bytes(8))]
                      for c in (0, 1, 0x7FFFFF, 0x800000, 0xFFFFFFFF) for p in (0, 3, 254, 255)]},
          {"name": f"?SetLocalPeerId{G}QEAAXE@Z", "ret": "void", "inputs": [lambda w: [generator(w, 5, 255), 7]]},
          {"name": f"?IsTemporary{G}QEAA_NVEntityId@@@Z", "ret": "bool",
           "inputs": [[0, i] for i in (0, 5, 0xFFFFFFFF, 0x100000000, 2**63, INVALID)]}]
