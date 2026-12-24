"""code/crygame/entity: the per-frame update of entities and components"""
import random
import struct

import entity_scene as es
from entity_scene import COMPONENT_CLASS, ENTITY_CLASS, FAKES, READY, bucket, by_value, crc, scene
from spies import Vtables, spy

rng = random.Random(4)
CASES = []
SYSU, STEP, MGR = "@CEntitySystemUpdater@@", "@CStepEntityUpdater@@", "@CFcxEntityUpdateManager@@"
METHOD = "P8UnknownType@@EAAXMW4EEntityUpdateFlags@@@Z"
TRY_WAIT = "?TryWait@Event@Gear@@QEAA_NXZ"
NOTIFY = f"?RegisterForCompletionNotification{MGR}QEAAXPEAVCEntitySystemUpdater@@@Z"
TRAVERSE = es.VT.table("traverse", {0: ("pu", 0), 1: ("p", 0), 2: ("p", lambda r: r.read(r.arg(0) + 0x38, 1)[0]), 3: ("pp", 0),
                                    4: ("pp", 0), 5: ("p", 0), 6: ("pp", 0), 7: ("pp", 0)})
UPDATE_METHOD, OTHER_METHOD = struct.unpack("<QQ", es.VT.table("method", {0: ("pfu", 0), 1: ("pfu", 0)}))
PASS_CLASS = ("CEntityUpdaterPassBase", "CEntityUpdaterPass")
PASS = es.table("pass", {0: ("pu", 0), 2: ("p", 0)})
FAKES = FAKES | es.VT.fakes | {
    TRY_WAIT: lambda r: r.read(r.arg(0), 1)[0], NOTIFY: spy(NOTIFY, "pp"),
    f"?OnEntityReady@CEntitySystem@@QEAAXV?${es.HANDLE[3:]}@Z": by_value("ready", "p")}
ARM = COMPONENT_CLASS + ("CArmComponent",)
CAMERA = COMPONENT_CLASS + ("CCameraComponent", "CDriveCameraComponent")
CLASSES = (COMPONENT_CLASS, ARM, CAMERA)
DISPENSERS = range(0x182D30C98, 0x182D30CC0, 8)  # one for each kind of queue
DELTA = "?ms_deltaTime@CEntitySystemUpdater@@0MA"


def case(name, ret, build, seeds=40, fakes=None):
    CASES.append({"name": name, "ret": ret, "inputs": scene(build, seeds, rng), "fakes": FAKES | (fakes or {})})


def dispenser(s):
    """Spare nodes for a lock-free queue."""
    spare = s.w.alloc(bytes(16) * 12)
    for k in range(11):
        s.w.u64(spare + 16 * k, spare + 16 * (k + 1))
    return s.w.alloc(struct.pack("<QQ", spare, 0) + bytes(0x30))


def updater(s, traverse, cls, objects=(), step=0, level=0, passes=()):
    """A CEntitySystemUpdater with an empty lock-free queue, and a spare node for it."""
    w = s.w
    node = w.alloc(bytes(16))
    u = w.alloc(bytes(0x70))
    w.write(u, struct.pack("<Q", traverse))
    w.write(u + 8, w.vector([struct.pack("<Q", o) for o in sorted(objects)]) if objects else bytes(16))
    w.write(u + 0x18, struct.pack("<IIII", crc(cls), 0, step, level))
    w.write(u + 0x30, struct.pack("<QQQQQ", node, 0, node, 0, dispenser(s)))
    w.u64(node, u + 0x30)
    w.write(u + 0x60, w.vector([struct.pack("<Q", p) for p in passes]) if passes else bytes(16))
    return u


def traverse(s, busy=0):
    return s.w.alloc(s.vt(TRAVERSE) + bytes(0x30) + bytes([busy]) + bytes(0x40))


def update_pass(s, method=UPDATE_METHOD, classes=PASS_CLASS):
    p = s.object(PASS, 0x20, classes)
    s.w.u64(p + 0x18, method)
    return p


def manager(s, r, objects=(), levels=3, done=1):
    """A CFcxEntityUpdateManager: levels of two steps, each with updaters for some classes. `objects`: (class, object)."""
    w = s.w
    m = w.alloc(s.vt(es.UPDATER) + bytes(0xA8))
    w.u64(w.va(es.GLOBALS["updater"]), m)
    s.place_tree(m + 8, {})
    s.steps, out = [], []
    for n in range(levels):
        at = w.alloc(bytes(0x70))
        for step in (0, 1):
            t = traverse(s)
            kinds = {}
            for c in sorted({c for c, _ in objects}):
                if r.random() < 0.7:
                    held = [o for d, o in objects if d == c and r.random() < 0.5]
                    u = updater(s, t, c, held, step, n, [update_pass(s, classes=r.choice([PASS_CLASS, PASS_CLASS[:1]]))])
                    kinds[crc(c)] = u
            w.write(at + 0x38 * step, s.hashmap(kinds, 8, "<I")[:0x20] + struct.pack("<QIIQ", t, step, n, 0))
            s.steps.append(at + 0x38 * step)
        out.append(at)
    if out:
        w.write(m + 0x60, w.vector([struct.pack("<Q", x) for x in out]))
    w.u64(m + 0x70, done)
    for at in DISPENSERS:
        w.u64(at, dispenser(s))
    return m


# --- one class's updater
def one_updater(s, r, i):
    objects = [s.w.alloc(bytes(16)) for _ in range(5)]
    held = [o for o in objects if r.random() < 0.6]
    manager(s, r, done=i % 3 != 0)
    u = updater(s, traverse(s), "CArmComponent", held, i & 1)
    s.w.u32(u + 0x1C, i >> 1 & 1)
    return [u, r.choice(objects), i >> 2 & 1]


case(f"?RegisterObject{SYSU}QEAA_NPEAX_N@Z", "bool", one_updater, 60)
case(f"?UnregisterObject{SYSU}QEAA_NPEAX_N@Z", "bool", one_updater, 60)


def run(s, r, i, as_pass=False):
    s.w.f32(s.w.va(DELTA), 1 / 30 + i)
    u = updater(s, traverse(s), "CArmComponent", [s.w.alloc(bytes(16)) for _ in range(i % 5)], i & 1)
    if not as_pass:
        return [u, UPDATE_METHOD]
    p = update_pass(s)
    s.w.u64(p + 0x10, u)
    return [p]


case(f"?Update{SYSU}QEAAX{METHOD}@Z", "void", run, 12)
case("?Update@CEntityUpdaterPass@@UEAAXXZ", "void", lambda s, r, i: run(s, r, i, True), 12)
POSTPONE = "?PostponeRegister@CEntityUpdateTraverseAll@@AEAAXPEAVCEntityUpdaterPassBase@@@Z"
case(f"?AddUpdatePass{SYSU}QEAAXPEAVCEntityUpdaterPassBase@@@Z", "void",
     lambda s, r, i: [updater(s, traverse(s, i & 1), "CArmComponent", passes=[update_pass(s)] * (i >> 1)), update_pass(s)], 8,
     {POSTPONE: spy(POSTPONE, "pp")})


# --- a step at a level
def step(s, r, i):
    objects = [(c, s.w.alloc(bytes(16))) for c in ("A", "B", "C") for _ in range(3)]
    manager(s, r, objects, 1, done=i % 4 != 0)
    return s.steps[i & 1], *r.choice(objects)


def class_and(extra):
    def build(s, r, i):
        at, c, o = step(s, r, i)
        return [at, s.w.alloc(struct.pack("<I", crc(c))), extra or o]
    return build


case(f"?UnregisterObject{STEP}QEAAXVCStringID@@PEAX@Z", "void", class_and(0), 60)
case(f"?UpdateUpdater{STEP}QEAAXVCStringID@@{METHOD}@Z", "void", class_and(OTHER_METHOD), 40)


# --- the manager
def types(s, r, i):
    objects = [(c, s.w.alloc(bytes(16))) for c in ("A", "B", "C") for _ in range(2)]
    m = manager(s, r, objects, r.randrange(3))
    known = {crc(c): struct.pack("<Q", UPDATE_METHOD) for c in ("A", "B", "D") if r.random() < 0.7}
    s.place_tree(m + 8, known)
    return m, s.w.alloc(struct.pack("<I", crc(r.choice("ABCD"))))


case(f"?GetUpdateMethod@CEntityUpdateManager@@QEAA{METHOD}K@Z", "ptr",
     lambda s, r, i: (lambda m, c: [m, struct.unpack("<I", s.w.read(c, 4))[0]])(*types(s, r, i)), 30)
case(f"?RegisterNewTypeToUpdate{MGR}UEAAXVCStringID@@{METHOD}_N@Z", "void",
     lambda s, r, i: [*types(s, r, i), OTHER_METHOD, i % 4 != 0], 40)
ERASE = "?EraseUpdater@CEntityUpdateHierarchyLevel@@QEAAXVCStringID@@@Z"
case(f"?UnregisterTypeToUpdate{MGR}UEAAXVCStringID@@@Z", "void", lambda s, r, i: [*types(s, r, i)], 40,
     {ERASE: lambda r: r.m.calls.append((r.m.canon(r.arg(0)), r.read(r.arg(1), 4)))})


def placed(s, r, i):
    """An entity with components in the updaters of its level, or not yet."""
    f = READY | r.randrange(4) | (es.SLEEPING if r.random() < 0.1 else 0) | r.choice([0, es.NEVERREADY])
    parts = [0 if r.random() < 0.2 else {"classes": r.choice(CLASSES), "updates": r.randrange(4)} for _ in range(r.randrange(5))]
    e = s.entity(9, flags=f, components=parts, level=r.randrange(4))
    known = [("CEntity", e)] + [(r.choice(["CCameraComponent", "CArmComponent"]), c) for c in s.components(e) if c]
    return manager(s, r, known, r.choice([0, 1, 4, 4]), done=i % 4 != 0), e


NEW_PASS = {"?s_InjectUpdaterConfiguration@@YAXPEAVCEntitySystemUpdater@@@Z": spy("inject", "p")}


def component_of(s, r, i):
    m, e = placed(s, r, i)
    c = s.component(r.choice(CLASSES), s.handle(e), updates=i & 3)
    return [m, c]


for un, seeds in (("R", 80), ("Unr", 80)):
    case(f"?{un}egisterForUpdate{MGR}UEAAXPEAVCEntity@@_N@Z", "void", lambda s, r, i: [*placed(s, r, i), i & 1], seeds, NEW_PASS)
    case(f"?{un}egisterForUpdate{MGR}UEAAXPEAVCEntityComponent@@@Z", "void", component_of, seeds, NEW_PASS)
RESET, WAIT = "?Reset@Event@Gear@@QEAAXXZ", f"?WaitUntilDone{MGR}QEAAXXZ"
DONE = f"?OnCompletion{MGR}AEAAXW4EEntityUpdateStep@@@Z"
case(f"?UpdatePrivate{MGR}EEAAXMW4EEntityUpdateStep@@@Z", "void",
     lambda s, r, i: [manager(s, r, levels=i % 3), ("f", 0.25 + i), i >> 2 & 1], 12,
     {RESET: spy(RESET, "p"), WAIT: spy(WAIT, "p"), DONE: spy(DONE, "pu")})
