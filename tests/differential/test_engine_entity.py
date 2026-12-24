"""code/engine/entity: entities and components"""
import math
import random
import struct

import entity_scene as es
from entity_scene import (BINDING_CLASS, COMPONENT_CLASS, DUAL_CLASS, ENTITY_CLASS, FAKES, INVALID, READY, Scene, by_value, crc,
                          scene)
from spies import spy

rng = random.Random(2)
CASES = []


def case(name, ret, build, seeds=40, fakes=None, **kw):
    CASES.append({"name": name, "ret": ret, "inputs": scene(build, seeds, rng, **kw.pop("scene", {})),
                  "fakes": FAKES | (fakes or {})} | kw)


IN = "@CEntity@@"
BASE = "@CBaseEntity@@"
COMP = "@CEntityComponent@@"

# --- the classes themselves
for c in ("CBaseEntity", "CEntity", "CEntityComponent"):
    ptr = "?{}@" + c + "@@{}PEBUSHierarchyInfo@CDynamicType@@XZ"
    CASES += [{"name": ptr.format("GetClassHierarchyInfo", "SA"), "ret": "ptr", "inputs": [[]]},
              {"name": ptr.format("GetHierarchyInfo", "UEBA"), "ret": "ptr", "inputs": [[0]]}]

# --- CBaseEntity
CHANGE_ID = "?ChangeGenericEntityID@CEntitySystem@@QEAA_NV?$TEntityHandle@VCBaseEntity@@@@VEntityId@@@Z"


def with_ids(s):
    s.w.u64(s.system + 8, s.w.alloc(0x10))


def set_id(s, rng, i):
    with_ids(s)
    e = s.entity(rng.randrange(1, 2**63))
    return [e, rng.choice([5, 0xFFFFFFFF, 0x100000000, INVALID, 2**63 + 5])]


case(f"?SetSerializationId{BASE}AEAAXVEntityId@@@Z", "void", set_id, 12, fakes={CHANGE_ID: by_value(CHANGE_ID, "p.u", 1)})
case(f"?GetSerializationId{BASE}AEBA?AVEntityId@@XZ", "ptr", lambda s, r, i: [s.entity(r.getrandbits(64)), s.w.alloc(8)], 5)
case(f"?GetObjectTypeIdThis{BASE}AEBAAEBVCStringID@@XZ", "ptr",
     lambda s, r, i: [s.entity(1, classes=r.choice([ENTITY_CLASS, ENTITY_CLASS[:2], ENTITY_CLASS + ("CSectorEntity",)]))], 5)
case(f"?SetObjectTypeIdThis{BASE}AEAAXAEBVCStringID@@@Z", "void", lambda s, r, i: [s.entity(1), s.w.alloc(4)], 1)
D_ENTITY = "?ms_descriptor@CBaseEntity@@1VCNomadObjectDescriptorBSS@@A"
D_COMPONENT = "?ms_descriptor@CEntityComponent@@1VCNomadObjectDescriptorBSS@@A"


def registered(name, item=lambda s: []):
    return lambda s, r, i: (s.w.u8(s.w.va(name) + 0x10, i), item(s))[1]


case(f"?RegisterProperties{BASE}SAXXZ", "void", registered(D_ENTITY), 2)
case(f"?GetDescriptor{BASE}UEBAAEBVCNomadObjectDescriptor@@XZ", "ptr", registered(D_ENTITY, lambda s: [s.entity(1)]), 2)

# --- CEntityComponent
case(f"?GetDescriptor{COMP}UEBAAEBVCNomadObjectDescriptor@@XZ", "ptr",
     lambda s, r, i: (s.w.u8(s.w.va(D_COMPONENT) + 0x10, 1), [s.component()])[1], 1)
case(f"?IsAScriptKindOf{COMP}SA_NH@Z", "bool",
     lambda s, r, i: (s.w.u32(s.w.va(D_COMPONENT) + 0x1C, 5) if i > 1 else None, [[INVALID, 5, 5, 6][i]])[1], 4)
EVENT_DEF = "?ms_eventDef@CEntityComponent@@2VCEventClientDef@@A"
CASES.append({"name": f"?s_CreateEventClientDef{COMP}SAXPEAVCEventClientDef@@@Z", "ret": "void",
              "inputs": [[0], lambda w: [w.va(EVENT_DEF)], lambda w: [w.alloc(0x10)]]})
case(f"??0{COMP[1:]}QEAA@XZ", "ptr", lambda s, r, i: [s.w.alloc(r.randbytes(0x18))], 10)
case(f"??1{COMP[1:]}UEAA@XZ", "void", lambda s, r, i: [s.component(proxy=s.proxy(7, 0, 1 + i % 2))], 4)
case(f"?GetAliasName{COMP}UEBAPEBDXZ", "ptr", lambda s, r, i: [s.component()], 1)
case(f"?GetObjectTypeNameThis{COMP}AEBAPEBDXZ", "ptr", lambda s, r, i: [s.component(BINDING_CLASS)], 1)
case(f"?GetHasAliasName{COMP}AEBA_NXZ", "bool", lambda s, r, i: [s.component(alias=["", "Arm", "x"][i])], 3)


def set_flags(s, rng, i):
    p = s.handle(s.entity(5)) if i & 1 else s.proxy(5)
    return [s.component(proxy=p, updates=i >> 1 & 3, flags=i & 3), i >> 3 & 3]


case(f"?SetUpdateFlags{COMP}QEAAXI@Z", "void", set_flags, 32)

# --- CEntity: what the tests below share
H = "V?$TEntityHandle@VCEntity@@@@"
VEC = "AEBV?$ndVec_tpl@M$02@@"
ANG = "AEBV?$ndAngle3@M@@"
MAT = "AEBU?$Matrix44_tpl@M@@"
CP = "PEAVCEntityComponent@@"
SYS = "@CEntitySystem@@"
ON_ENTITY = {n: by_value(n, "p") for n in (f"?OnEntity{x}{SYS}QEAAX{H}@Z" for x in ("Initialize", "Finalize", "Ready", "Unload"))}
LOOKUPS = "?m_lookUpMap@CEntityComponentLookUpManager@@0V?$ndMap@UCEntityComponentLookUpKey@@PEAVCEntityComponentLookUp@@" \
          "U?$IsLessThanFunctor@UCEntityComponentLookUpKey@@@Gear@@VndMapContainerInterface@@V?$TagMarker@$0A@@4@@@A"
ARM_CLASS = COMPONENT_CLASS + ("CArmComponent",)
LEG_CLASS = COMPONENT_CLASS + ("CLimbComponent", "CLegComponent")


def matrix(r, small=False):
    """A turned and moved one, as CEntity keeps them: rows."""
    a, b = r.uniform(-3, 3), r.uniform(-1.5, 1.5)
    ca, sa, cb, sb = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
    pos = [r.uniform(-1, 1) * (3 if small else 5000) for _ in range(3)]
    return struct.pack("<16f", cb * ca, cb * sa, -sb, 0, -sa, ca, 0, 0, sb * ca, sb * sa, cb, 0, *pos, 1)


def vec(s, r, k=100.0):
    return s.w.alloc(struct.pack("<3f", *(r.uniform(-k, k) for _ in range(3))))


def spec(r, events=True):
    """One component, or an empty slot."""
    kind = r.choice([None, COMPONENT_CLASS, ARM_CLASS, LEG_CLASS])
    if kind is None:
        return 0
    return {"classes": kind, "updates": r.randrange(4), "flags": r.randrange(4), "finalize": r.randrange(2),
            "presave": r.randrange(2), "events": [("CEntityMoveEvent",), ("CEntityFinalizeEvent",), (),
                                                  ("CEntityFinalizeEvent", "CEntityMoveEvent")][r.randrange(4)] if events else ()}


def flags(r, *names):
    """READY or so, with some of the bits at random."""
    f = r.choice([READY, READY, es.SHOULD | es.VISIBLE]) | r.randrange(4)
    for n in names or (es.SLEEPING, es.GARBAGE, es.REMOVING, es.LOADED, es.SHOULD, es.VISIBLE, es.NEVERREADY):
        f = f | n if r.random() < 0.4 else f & ~n
    return f


def entity(s, r, *names, n=None, **kw):
    s.place_tree(s.w.va(LOOKUPS), {})
    kw = {"flags": flags(r, *names), "components": [spec(r) for _ in range(r.randrange(5) if n is None else n)],
          "awake": r.choice([0, 0, 1, 2, 30]), "matrix": matrix(r), "refs": 2, "sector": r.choice([-1, 5]),
          "level": r.randrange(3)} | kw
    return s.entity(r.randrange(1, 2**63), **kw)


def bound(s, r, e, i):
    """The states of the binding: none, there but not bound, bound, logically bound."""
    s.w.u32(e + 0x60, s.w.m.u64(e + 0x60) & 0xFFFFFFFF & ~es.BOUND | (es.BOUND if i & 1 else 0))
    if i & 6:
        parent = s.entity(r.randrange(1, 2**63), matrix=matrix(r))
        c = s.binding(e, parent=s.handle(parent), logical=i >> 2 & 1, bound=1, apply=r.choice([0, 1, 2, 2, 4]),
                      local=matrix(r, True))
        s.w.write(c + 0x60, matrix(r))
        s.addref(s.handle(parent))
        return c


ASIN = {"imports": {"asinf": lambda r: ("f", math.asin(max(-1.0, min(1.0, r.f32(0)))))}}


def simple(name, ret="void", *args, states=(), seeds=30, fakes=None, bind=False, prepare=None, **kw):
    """A case on an entity in any state; `args`: values or fn(s, r, i)."""
    def build(s, r, i):
        e = entity(s, r, *states, **kw)
        if bind:
            bound(s, r, e, i)
        if prepare:
            prepare(s, r, i, e)
        return [e] + [a(s, r, i) if callable(a) else a for a in args]
    case(name, ret, build, seeds, fakes=ON_ENTITY | (fakes or {}), **ASIN)


bit = lambda s, r, i: r.randrange(2)

# --- CEntity: flags and getters
for n, ret, args in ((f"?GetIsLargeEntity{IN}AEBA_NXZ", "bool", ()), (f"?GetIsStatic{IN}AEBA_NXZ", "bool", ()),
                     (f"?SetIsLargeEntity{IN}QEAAX_N@Z", "void", (bit,)), (f"?SetIsStatic{IN}AEAAX_N@Z", "void", (bit,))):
    simple(n, ret, *args, states=(es.LARGE, es.STATIC), seeds=10)
simple(f"?AddToSecto{IN}QEAAXH@Z", "void", 77, seeds=2)
simple(f"?RemoveFromSecto{IN}QEAAXH@Z", "void", 5, seeds=8)
simple(f"?GetHierarchyLevel{IN}QEAAIXZ", "u32", seeds=4)
simple(f"?GetComponentByIndex{IN}QEAA{CP}I@Z", "ptr", lambda s, r, i: r.randrange(3), n=3, seeds=5)
simple(f"?GetArchetypeResId{IN}QEBA?AVCPathID@@XZ", "ptr", lambda s, r, i: s.w.alloc(8), archetype=0x1234567890, seeds=1)
simple(f"?PreLoad{IN}MEAAXXZ", seeds=3)
simple(f"?PostLoad{IN}AEAAXXZ", states=(es.SLEEPING, es.SERIALIZING), seeds=10)
simple(f"?IsOkToUpdate{IN}QEBA_NXZ", "bool", states=(es.SLEEPING, es.GARBAGE, es.REMOVING, es.SHOULD), seeds=60)
simple(f"?SetSleep{IN}QEAAX_N@Z", "void", bit, seeds=20)
simple(f"?Update{IN}UEAAXMW4EEntityUpdateFlags@@@Z", "void", ("f", 0.1), 1, seeds=20)
simple(f"?Awake{IN}QEAAXXZ", seeds=10)
simple(f"?SetRemoving{IN}QEAAX_N@Z", "void", bit, seeds=20)
simple(f"?SetUpdateFlags{IN}QEAAXI@Z", "void", lambda s, r, i: r.randrange(4), seeds=30)
simple(f"?OnRegisterForUpdate{IN}QEAAXXZ", seeds=10)
simple(f"?SetAlwaysLoaded{IN}QEAAX_N@Z", "void", bit, states=(es.ALWAYS,), seeds=10)
simple(f"?UpdateSector{IN}QEAAXXZ", seeds=2)
ON_FIBER = "?IsOnFiber@CBudgetTimer@@QEBA_NXZ"
CHECK_TIMER = "?CheckTimerFromFiber@CBudgetTimer@@QEBAXXZ"


def fiber(result):
    return {ON_FIBER: spy(ON_FIBER, "p", result), CHECK_TIMER: spy(CHECK_TIMER, "p")}


FIBER = fiber(lambda r: r.read(r.arg(0) + 0x20, 1)[0])
set_fiber = lambda s, r, i, e: s.w.u8(s.budget + 0x20, i & 1)
simple(f"?IsLoaded{IN}QEBA_NXZ", "bool", states=(es.LOADED, es.ONFIBER), seeds=16, fakes=FIBER, prepare=set_fiber)

# --- the calls to every component
simple(f"?SetShouldUpdate{IN}UEAAX_N@Z", "void", bit)
simple(f"?SetIsVisible{IN}QEAAX_N@Z", "void", bit)
simple(f"?Reset{IN}UEAAXXZ")
simple(f"?ShutDown{IN}UEAAXXZ")
simple(f"?PreUnload{IN}QEAAXXZ")
simple(f"?UnloadAsynchData{IN}UEAAXXZ")
simple(f"?PreSave{IN}UEAA_NXZ", "bool")
simple(f"?Validate{IN}UEAAXAEAVCBaseErrorReport_Legacy@@@Z", "void", lambda s, r, i: s.world)
simple(f"?Initialize{IN}UEAAXXZ", states=(es.INITIALIZING, es.INITIALIZED, es.LOOKUP), fakes=FIBER, prepare=set_fiber)


def family(s, r, i, e):
    """A parent and children for it, and events' clients."""
    set_fiber(s, r, i, e)
    if i & 2:
        parent = s.entity(r.randrange(1, 2**63), level=r.randrange(3)) if i & 4 else None
        children = [s.entity(r.randrange(1, 2**63), level=r.randrange(4)) for _ in range(r.randrange(3))]
        for c in children[:1]:
            below = s.entity(r.randrange(1, 2**63), level=1)
            s.binding(c, parent=s.handle(e), children=[s.handle(below)])
        dead = [s.proxy(12345, 0, 3)] if r.random() < 0.3 else []
        s.binding(e, parent=s.handle(parent) if parent else None, children=[s.handle(c) for c in children] + dead, bound=i >> 2 & 1)
    if i & 8:
        s.w.u64(e + 0xB0, s.broadcaster([s.client() for _ in range(r.randrange(1, 3))]))


def set_name(r):  # CBaseEvent::SetEventName: puts the name in a bank
    r.m.calls.append(r.cstr(1))
    r.write(r.arg(0) + 8, b"name")


simple(f"?FinalizeLoad{IN}UEAA_NXZ", "bool", states=(es.LOADED, es.GARBAGE, es.ONFIBER), seeds=60,
       fakes=FIBER | {"?SetEventName@CBaseEvent@@QEAAXPEBD@Z": set_name}, prepare=family)
simple(f"?ComputeHierarchyLevel{IN}QEAAXXZ", seeds=40, prepare=family)
simple(f"?GetHierarchyEntities{IN}QEAAXAEAV?$ndVector@V?$TEntityHandle@VCEntity@@@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@"
       "$0A@@@@Z", "void", lambda s, r, i: s.w.alloc(bytes(16)), seeds=30, prepare=family)


def tower(s, r, i, e):
    """Entities bound to each other, `i` high."""
    s.w.u32(e + 0x60, s.w.m.u64(e + 0x60) & 0xFFFFFFFF | (es.BOUND if i % 5 else 0))
    for k in range(i % 4):
        parent = s.entity(r.randrange(1, 2**63), matrix=matrix(r), flags=READY | (es.BOUND if r.random() < 0.8 else 0))
        s.binding(e, parent=s.handle(parent), bound=1, logical=r.randrange(2))
        s.addref(s.handle(parent))
        e = parent
    if i & 8:
        s.binding(e, bound=r.randrange(2))


SECTOR_AT = f"?GetSectorIdFromPos@CWorld@@QEBAH{VEC}_N@Z"
META = f"?GetMetaSectorId@CMetaSectorHelper@@QEAAHAEB{H}@Z"


def sector_at(r):
    r.m.calls.append((r.read(r.arg(1), 12), r.arg(2) & 0xFF))
    return 1234


simple(f"?GetHierarchyRoot{IN}QEAA?A{H}XZ", "ptr", lambda s, r, i: s.w.alloc(8), seeds=20, prepare=tower)
simple(f"?GetLogicalPos{IN}QEBA?AV?$ndVec_tpl@M$02@@XZ", "ptr", lambda s, r, i: s.w.alloc(12), seeds=40, prepare=tower)
simple(f"?GetLogicalSector{IN}QEBAHXZ", "u32", states=(es.LARGE,), seeds=60, prepare=tower,
       fakes={SECTOR_AT: sector_at,
              META: lambda r: [r.m.calls.append((r.m.canon(r.arg(0)), r.m.canon(r.m.u64(r.arg(1))))), INVALID, 9][
                  1 + (r.m.u64(r.m.u64(r.arg(1))) & 1)]})

# --- place
simple(f"?GetLocalBBox{IN}QEBAXAEAV?$ndVec_tpl@M$02@@0@Z", "void", vec, vec, seeds=2,
       prepare=lambda s, r, i, e: s.w.write(e + 0x78, r.randbytes(24)))
simple(f"?SetLocalBBox{IN}QEAAX{VEC}0_N@Z", "void", vec, vec, bit, states=(es.USERBBOX,), seeds=12)
simple(f"?GetBBox{IN}QEBAXAEAV?$ndVec_tpl@M$02@@0@Z", "void", vec, vec, seeds=20,
       prepare=lambda s, r, i, e: s.w.write(e + 0x78, struct.pack("<6f", *(r.uniform(-9, 0) for _ in range(3)),
                                                                  *(r.uniform(0, 9) for _ in range(3)))))


def movable(s, r, i, e):
    bound(s, r, e, i)
    if i & 8:
        s.w.u64(e + 0xB0, s.broadcaster([s.client()]))


def moves(name, *args, seeds=48):
    simple(name, "void", *args, states=(es.GARBAGE, es.LOOKUP), seeds=seeds, prepare=movable)


comp = lambda s, r, i: r.choice([0, s.component()])
mat = lambda s, r, i: s.w.alloc(matrix(r))
moves(f"?SetMatrix{IN}QEAAX{MAT}{CP}@Z", mat, comp)
moves(f"?SetWorldMatrix{IN}AEAAX{MAT}@Z", mat, seeds=3)
moves(f"?UpdateWorldMatrix{IN}QEAAX{MAT}{CP}@Z", mat, comp, seeds=4)
for n in (f"?SetMatrix{IN}QEAAX{MAT}{CP}@Z", f"?UpdateWorldMatrix{IN}QEAAX{MAT}{CP}@Z"):  # where it is already, but for one number
    def same(s, r, i, n=n):
        e = entity(s, r)
        m = list(struct.unpack("<16f", s.w.read(e + 0x20, 64)))
        if i:
            m[i - 1] += 1
        return [e, s.w.alloc(struct.pack("<16f", *m)), 0]
    [c for c in CASES if c["name"] == n][0]["inputs"] += scene(same, 17, rng)
moves(f"?SetPos{IN}QEAAX{VEC}{CP}@Z", vec, comp)
moves(f"?SetPos{IN}QEAAXV?$ndVec_tpl@M$02@@@Z", vec)
ang = lambda s, r, i: vec(s, r, 3.0)
moves(f"?SetAngles{IN}QEAAX{ANG}{CP}@Z", ang, comp)
moves(f"?SetAngles{IN}QEAAXV?$ndAngle3@M@@@Z", ang)
moves(f"?SetPosAndAngles{IN}QEAAX{VEC}{ANG}{CP}@Z", vec, ang, comp)


def quat(s, r, i):
    q = [r.uniform(-1, 1) for _ in range(4)]
    n = sum(x * x for x in q) ** 0.5
    return s.w.alloc(struct.pack("<4f", *(x / n for x in q)))


moves(f"?SetOrientation{IN}QEAAXAEBV?$Quaternion4@M@Gear@@{CP}@Z", quat, comp)
moves(f"?SetLocalPos{IN}QEAAX{VEC}@Z", vec)
moves(f"?SetLocalAngles{IN}QEAAX{ANG}@Z", ang)
out = lambda s, r, i: s.w.alloc(bytes(16))
simple(f"?GetAngles{IN}QEBA?AV?$ndAngle3@M@@XZ", "ptr", out, seeds=10)
simple(f"?GetOrientation{IN}QEBA?AV?$Quaternion4@M@Gear@@XZ", "ptr", out, seeds=30)
simple(f"?GetLocalPos{IN}QEBA?AV?$ndVec_tpl@M$02@@XZ", "ptr", out, seeds=16, bind=True)
simple(f"?GetLocalAngles{IN}QEBA?AV?$ndAngle3@M@@XZ", "ptr", out, seeds=16, bind=True)
simple(f"?IsBound{IN}QEBA_NXZ", "bool", seeds=8, bind=True)
simple(f"?IsLogicalBound{IN}QEBA_NXZ", "bool", seeds=8, bind=True)

# --- components
CID = "AEBVCStringID@@"
VCOMP = "V?$ndVector@PEAVCEntityComponent@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
MISSION_CLASS = COMPONENT_CLASS + ("CMissionComponent",)
LOADING_CLASS = COMPONENT_CLASS + ("CLoadingInProgressComponent",)
TYPES = ("CArmComponent", "CLimbComponent", "CLegComponent", "CEntityComponent", "CBindingComponent", "CHeadComponent")
type_id = lambda s, r, i: s.w.alloc(struct.pack("<I", crc(r.choice(TYPES))))


def pools(s, r, i=0, e=None):
    """The factory knows arms, legs and bindings; it keeps those it has made."""
    s.set_system({}, {"CArmComponent": s.component(ARM_CLASS, updates=r.randrange(4), finalize=r.randrange(2)),
                      "CLegComponent": s.component(LEG_CLASS, updates=r.randrange(4), finalize=r.randrange(2)),
                      "CBindingComponent": s.component(BINDING_CLASS, size=0x200)}, {},
                 pending=[s.component()] if r.random() < 0.5 else [])
    if e:
        set_fiber(s, r, i, e)
        if i & 1:  # the binding is one of the components, as in the game
            c = s.binding(e)
            held = s.components(e)
            if held:
                s.w.u64(s.w.m.u64(e + 0x98) + 8 * r.randrange(len(held)), c)
        if i & 2:
            s.w.u64(e + 0xB0, s.broadcaster([s.client()]))
        s.w.u32(s.w.m.u64(e + 0x90) + 0x24, i % 3)  # locks


gone = dict(states=(es.INITIALIZED, es.LOOKUP, es.LOADED), prepare=pools, fakes=FIBER)
simple(f"?Destroy{IN}QEAAXXZ", seeds=40, **gone)
simple(f"?MarkAsGarbage{IN}QEAAXXZ", seeds=30, **gone)


def unlocked(r):
    at = r.arg(0) + 0x24
    r.write(at, struct.pack("<h", struct.unpack("<h", r.read(at, 2))[0] - 1))


REMOVE_ENTITY = f"?RemoveEntity@CWorld@@QEAAXAEB{H}@Z"
world_removes = lambda r: r.m.calls.append(("world", r.m.canon(r.arg(0)), r.m.canon(r.m.u64(r.arg(1)))))
UNLOCK_SLOT = struct.unpack_from("<Q", es.RESOURCES, 8 * 3)[0]
unlock_spy = es.VT.fakes[UNLOCK_SLOT]
simple(f"?DestroyForReload{IN}UEAAXXZ", seeds=30, states=(es.INITIALIZED, es.LOOKUP), prepare=pools,
       fakes=FIBER | {REMOVE_ENTITY: world_removes, UNLOCK_SLOT: lambda r: (unlock_spy(r), unlocked(r))[0]})
simple(f"??1{IN[1:]}UEAA@XZ", seeds=10, **gone)
case(f"??0{IN[1:]}QEAA@XZ", "ptr", lambda s, r, i: [s.w.alloc(r.randbytes(0xC0))], 6)
simple(f"?GetComponentNoLookup{IN}QEBA{CP}{CID}@Z", "ptr", type_id, seeds=60)
simple(f"?GetComponent{IN}QEBA{CP}{CID}@Z", "ptr", type_id, seeds=60, states=(es.LOOKUP,))
simple(f"?CreateComponent{IN}QEAA{CP}{CID}@Z", "ptr", type_id, seeds=40, **gone)
simple(f"?CreateComponentFromFactory{IN}AEBA{CP}VCStringID@@@Z", "ptr", type_id, seeds=20, **gone)
simple(f"?CreateBindingComponent{IN}QEAAPEAVCBindingComponent@@XZ", "ptr", seeds=20, **gone)
a_component = lambda s, r, i: s.component(r.choice([ARM_CLASS, BINDING_CLASS, DUAL_CLASS]), updates=r.randrange(4),
                                         finalize=r.randrange(2))
simple(f"?AddComponent{IN}QEAAX{CP}@Z", "void", a_component, seeds=50, **gone)
simple(f"?AddAndInitComponent{IN}QEAAX{CP}@Z", "void", a_component, seeds=50, **gone)
simple(f"?RemoveNullComponents{IN}QEAAXXZ", seeds=40)


def remove_component(s, r, i):
    e = entity(s, r, es.LOADED, es.ONFIBER, es.LOOKUP)
    pools(s, r, i, e)
    return [e, r.choice(s.components(e) + [0, s.component()]), r.randrange(2)]


case(f"?RemoveComponent{IN}QEAAX{CP}_N@Z", "void", remove_component, 80, fakes=FIBER | ON_ENTITY)


def from_source(s, r, i):
    types = [r.choice(TYPES) for _ in range(r.randrange(1, 4))]
    source, target = entity(s, r, es.LOOKUP, n=4), entity(s, r, es.LOOKUP, es.LOADED, n=1)
    s.set_system({}, {t: s.component(COMPONENT_CLASS + (t,), flags=3) for t in sorted(set(types)) if t != "CHeadComponent"}, {})
    return [s.w.alloc(s.w.vector([struct.pack("<I", crc(t)) for t in types])), s.w.alloc(struct.pack("<Q", s.handle(source))),
            s.by_value(s.handle(target))]


case(f"?CreateAndSetupComponentsFromSource{IN}SAXAEBV?$ndVector@VCStringID@@VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"
     f"AEB{H}V3@@Z", "void", from_source, 40, fakes=FIBER)

# --- events
EV = "PEAVCEventClientBase@@"


def on_event(s, r, i):
    e = entity(s, r, *[(es.GARBAGE,), (es.REMOVING,), (es.LOOKUP,), (es.LOOKUP,)][i % 4], n=4)
    if i & 1:
        s.w.u64(e + 0xB0, s.broadcaster([s.client() for _ in range(2)]))
    return [e, s.event(r.choice(["CEntityMoveEvent", "CEntityMoveEvent", "CEntityFinalizeEvent"]))]


case(f"?OnEvent{IN}UEAAXAEBVCBaseEvent@@@Z", "void", on_event, 60)


def entity_moved(s, r, i):
    e = entity(s, r, es.LOOKUP, es.GARBAGE, n=3)
    if i & 3:
        c = s.binding(e, classes=[BINDING_CLASS, DUAL_CLASS][i >> 1 & 1])
        s.w.u8(c + 0x101, i >> 2 & 1)
    return [e, comp(s, r, i)]


DUAL_MATRIX = f"?SetDualWorldMatrix@CDualBindingComponent@@QEAAX{MAT}@Z"
case(f"?OnEntityMove{IN}UEAAX{CP}@Z", "void", entity_moved, 48, fakes={DUAL_MATRIX: spy(DUAL_MATRIX, "pp")})


def event_client(s, r, i):
    e = entity(s, r)
    clients = [s.client() for _ in range(3)]
    if i % 4:
        s.w.u64(e + 0xB0, s.broadcaster(clients[:i % 4]))
    return [e, r.choice(clients)]


case(f"?AddEventClient{IN}QEAAX{EV}@Z", "void", event_client, 16)
case(f"?RemoveEventClient{IN}QEAAX{EV}@Z", "void", event_client, 24)

# --- resources and archetypes
GET_RESOURCE = "?GetResource@CResourceManager@@QEAA?AV?$CSmartResourcePtr@VCResource@@@@AEBVCPathID@@AEBVCStringID@@@Z"
EXISTING = "?GetExistingResource@CResourceManager@@QEAAPEAVCResource@@AEBVCPathID@@@Z"
CREATE = "?CreateResource@CResourceManager@@AEAAPEAVCResource@@AEBVCPathID@@AEBVCStringID@@@Z"


def got_resource(r):
    """The one at 0x80 of the manager, with a new reference."""
    found = r.m.u64(r.arg(0) + 0x80)
    r.m.calls.append(("get", r.read(r.arg(2), 8), r.read(r.arg(3), 4)))
    if found:
        r.write(found + 8, struct.pack("<i", struct.unpack("<i", r.read(found + 8, 4))[0] + 1))
    r.write(r.arg(1), struct.pack("<QQ", found, 0))
    return r.arg(1)


def existing(r):
    r.m.calls.append(("existing", r.read(r.arg(1), 8)))
    return r.m.u64(r.arg(0) + 0x88)


def created(r):
    r.m.calls.append(("create", r.read(r.arg(1), 8), r.read(r.arg(2), 4)))
    return r.m.u64(r.arg(0) + 0x80)


GETTING = {GET_RESOURCE: got_resource, EXISTING: existing, CREATE: created}


def library(s, r, i, e):
    a = s.resource(refs=r.randrange(1, 3), loaded=i & 1, failed=i >> 1 & 1, id=0x1122334455, archetype=0xABCDEF)
    s.w.u64(s.manager + 0x80, 0 if i % 7 == 6 and not e else a)
    s.w.u64(s.manager + 0x88, a if i & 4 else 0)
    s.w.u64(s.w.va("?ms_instance@CEntityLibraryManager@@1PEAV1@EA"), s.w.alloc(s.vt(LIBRARY) + bytes(0x40)))


LIBRARY = es.VT.table("library", {8: ("p..", lambda r: (r.write(r.arg(1), struct.pack("<Q", 0x7777)), r.arg(1))[1]), 9: ("p.p", 0)})
FAKES |= {k: v for k, v in es.VT.fakes.items() if k not in FAKES}
PATH = 0x99AABBCCDD
simple(f"?SetupEntityRes{IN}AEAAXXZ", seeds=1)
simple(f"?SetEntityRes{IN}QEAAXPEAVCResourceContainer@@@Z", "void", lambda s, r, i: s.resource(), seeds=1)
simple(f"?GetResourceCount{IN}AEBAIXZ", "u32", seeds=2, prepare=lambda s, r, i, e: s.w.u32(s.w.m.u64(e + 0x90) + 0x38, 7 * i))
RESERVE = "?Reserve@CResourceContainer@@QEAAXK@Z"
simple(f"?SetResourceCount{IN}AEAAXI@Z", "void", 12, seeds=1, fakes={RESERVE: spy(RESERVE, "pu")})
some_library = lambda s, r, i, e: library(s, r, i, 0)
simple(f"?AddResource{IN}QEAAHAEBVCPathID@@{CID}@Z", "u32", lambda s, r, i: s.w.alloc(struct.pack("<Q", PATH)), type_id, seeds=14,
       fakes=GETTING, prepare=some_library)
simple(f"?AddResource{IN}QEAAHPEBD{CID}@Z", "u32", lambda s, r, i: s.w.cstr("graphics\\Arm.xbg"), type_id, seeds=14, fakes=GETTING,
       prepare=some_library)
for state in (INVALID, PATH, 0x1122334455):
    for n, ret, args in ((f"?GetArchetypeId{IN}QEBA_KXZ", "u64", ()),
                         (f"?SetArchetype{IN}QEAAXPEAVCEntityArchetypeRes@@@Z", "void",
                          (lambda s, r, i: r.choice([0, s.resource(id=0x1122334455), s.resource(id=0x5555)]),)),
                         (f"?SetArchetype{IN}QEAAXVCPathID@@@Z", "void", (lambda s, r, i: r.choice([INVALID, PATH, 0x5555]),)),
                         (f"?SetArchetypeResId{IN}AEAAXVCPathID@@@Z", "void", (lambda s, r, i: r.choice([INVALID, PATH, 0x5555]),)),
                         (f"?GetResourceDep{IN}UEAAXPEAVCResourceContainer@@W4EResourceDep@@@Z", "void",
                          (lambda s, r, i: r.choice([0, s.resource(), s.resource()]), lambda s, r, i: r.choice([1, 0x100, 0x108])))):
        simple(n, ret, *args, seeds=20, fakes=GETTING, prepare=library, archetype=state)
        if state != INVALID:
            more = CASES.pop()
            next(c for c in CASES if c["name"] == n)["inputs"] += more["inputs"]

# --- layers
DEFAULT_LAYER = "?GetDefaultMBlockLayerId@CMissionBlockManager@@QEBA_KXZ"


def layered(s, r, i, e):
    s.w.u64(s.w.va("?ms_instance@CMissionBlockManager@@1PEAV1@EA"), s.w.alloc(bytes(64)))
    for c in s.components(e):
        if c:
            s.w.write(c + 0x18, struct.pack("<QI", r.choice([INVALID, 0x5000, 0]), r.choice([INVALID & 0xFFFFFFFF, 0x77])))


def layers(name, ret, *args):
    def build(s, r, i):
        e = entity(s, r, es.SERIALIZING, es.LOOKUP, components=[{"classes": c} for c in
                                                                r.choice([(ARM_CLASS,), (MISSION_CLASS,), (LOADING_CLASS, MISSION_CLASS)])])
        layered(s, r, i, e)
        return [e] + [s.w.alloc(bytes(8)) for _ in args]
    case(name, ret, build, 60, fakes={DEFAULT_LAYER: spy("default layer", "p", 0x4242)})


layers(f"?GetCategoryId{IN}QEBA?AVCStringID@@XZ", "ptr", 1)
layers(f"?GetEntityLayerId{IN}QEBA_KXZ", "u64")
layers(f"?GetCategoryAndLayerId{IN}QEBAXAEAVCStringID@@AEA_K@Z", "void", 1, 1)

# --- binding
BC, DC = "@CBindingComponent@@", "@CDualBindingComponent@@"
SIMPLE_ANIMATION = COMPONENT_CLASS + ("CGraphicComponent", "CSimpleAnimationComponent")


def named(name, inner):
    """Logs the bone's name, which is passed by reference, too."""
    return lambda r: (r.m.calls.append(r.read(r.arg(2), 4)), inner(r))[1]


BINDS = {n: named(n, by_value(n, "p..ub")) for n in (f"?Bind{BC}QEAAX{H}{CID}K_N@Z", f"?BindDual{DC}QEAAX{H}{CID}K_N@Z")}
BINDS |= {n: spy(n, "pp") for n in (f"?Unbind{BC}QEAAXVEntityId@@@Z", f"?UnbindDual{DC}QEAAXVEntityId@@@Z",
                                    f"?InitDualBinding{DC}QEAAXPEAVCBindingComponent@@@Z")}
_dual = f"?CreateDualComponent@CSimpleAnimationComponent@@QEAAPEAV1@{H}@Z"
BINDS[_dual] = by_value(_dual, "p")


def may_bind(s, r, e, dual, other):
    """Gives `e` a binding of either kind, or none, among its components."""
    kind = r.choice([None, BINDING_CLASS] + [DUAL_CLASS] * 2 * dual)
    if kind:
        up = r.random() < 0.5
        c = s.binding(e, classes=kind, bound=up, parent=other if up and r.random() < 0.6 else None)
        if c and up and s.w.m.u64(c + 0x30) == other:
            s.addref(other)
        s.w.u64(s.w.m.u64(e + 0x98), c)


def binding_pair(s, r, i, unbind=False):
    dual = r.randrange(2)
    names = (es.INITIALIZED, es.INITIALIZING, es.BOUND, es.GARBAGE if r.random() < 0.3 else es.LARGE)
    comps = lambda: [{"classes": ARM_CLASS}, {"classes": SIMPLE_ANIMATION} if r.random() < 0.6 else 0]
    f = lambda d: flags(r, *names) & ~es.LOOKUP | (es.DUAL if d else 0)
    a, b = entity(s, r, components=comps(), flags=f(dual)), entity(s, r, components=comps(), flags=f(dual and r.random() < 0.6))
    ids = {s.w.m.u64(x + 8): s.handle(x) for x in (a, b)}
    s.set_system({"CEntity": ids}, {"CBindingComponent": s.component(BINDING_CLASS, size=0x200, finalize=0),
                                    "CDualBindingComponent": s.component(DUAL_CLASS, size=0x200, finalize=0)}, {})
    may_bind(s, r, a, dual, s.handle(b))
    may_bind(s, r, b, dual, s.handle(a))
    if unbind and (c := s.w.m.u64(a + 0x70)):
        children = [s.proxy(4444, 0, 2)] + [s.handle(b)] * r.choice([0, 1, 1, 1])
        for p in children:
            s.addref(p)
        s.w.write(c + 0x48, s.w.vector([struct.pack("<Q", p) for p in children]))
    return a, b


def bind_by_handle(s, r, i):
    a, b = binding_pair(s, r, i)
    child = s.handle(b) if i % 8 else s.invalid
    return [a, s.by_value(child), s.w.alloc(b"bone"), 6, r.randrange(2), r.randrange(4)]


def bind_by_id(s, r, i):
    a, b = binding_pair(s, r, i)
    return [a, s.w.m.u64(b + 8) if i % 8 else 99, s.w.alloc(b"bone"), 6, r.randrange(2), r.randrange(4)]


def unbind(s, r, i):
    a, b = binding_pair(s, r, i, True)
    return [a, s.w.m.u64(b + 8) if i % 8 else 99, r.randrange(4)]


case(f"?Bind{IN}QEAAX{H}{CID}I_NI@Z", "void", bind_by_handle, 200, fakes=FIBER | BINDS)
case(f"?Bind{IN}QEAAXVEntityId@@{CID}I_NI@Z", "void", bind_by_id, 40, fakes=FIBER | BINDS)
case(f"?Unbind{IN}QEAA_NVEntityId@@I@Z", "bool", unbind, 200, fakes=FIBER | BINDS)
simple(f"?GetDescriptor{IN}UEBAAEBVCNomadObjectDescriptor@@XZ", "ptr", seeds=1,
       prepare=lambda s, r, i, e: s.w.u8(s.w.va("?ms_descriptor@CEntity@@1VCNomadObjectDescriptorBSS@@A") + 0x10, 1))
