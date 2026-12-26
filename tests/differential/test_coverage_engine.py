"""Out-of-line type information and entity lifecycle steps, including compiler-generated wrappers."""
import random
import struct

import entity_scene as es
from spies import spy
from test_engine_entity import FIBER, ON_ENTITY, entity, family, pools, set_fiber, set_name

CASES = []
INFO = "PEBUSHierarchyInfo@CDynamicType@@XZ"
CLASSES = {
    "CBaseEvent": 2, "CEntityEvent": 3, "CEntityMoveEvent": 4, "CEntityFinalizeEvent": 4, "CPawnEvent": 4,
    "CCameraComponent": 3, "CBindingComponent": 3, "CDualBindingComponent": 4, "CLoadingInProgressComponent": 3,
    "CEntityArchetypeRes": 3, "CMissionComponent": 3, "?$CNomadDbObjectSeqId@E": 3, "?$CNomadDbObjectSeqId@G": 3,
}


def hierarchy(cls, level, instance):
    static = f"?GetClassHierarchyInfo@{cls}@@SA{INFO}"
    cache = f"?sm_HierarchyInfo@?1?{static}@4U?$SHierarchyInfoDecl@$0{level - 1}@4@A"

    def setup(w, warm):
        if warm:
            # Distinct cached IDs make an accidental reinitialization visible.
            w.write(w.va(cache), struct.pack("<QII", w.cstr("cached"), level, 0) + b"\xAD" * (level * 4))
        return [w.alloc(0x40)] if instance else []

    return {"name": f"?GetHierarchyInfo@{cls}@@UEBA{INFO}" if instance else static, "ret": "ptr",
            "inputs": [lambda w: setup(w, False), lambda w: setup(w, True)],
            "fakes": {"atexit": spy("atexit", "p")} if cls.startswith("?$") else {}}


for cls, level in CLASSES.items():
    CASES.extend(hierarchy(cls, level, instance) for instance in (False, True))


def phase(step):
    """Exercise each intermediate state directly, before the next step can overwrite its flags."""
    def build(s, rng, i):
        flags = rng.getrandbits(27) & ~(es.GARBAGE | es.ONFIBER | es.LOOKUP)
        if step == "FinalizeStep1" and i % 7 == 0:
            flags |= es.GARBAGE
        e = entity(s, rng, n=i % 6, flags=flags)
        if step == "FinalizeStep2":
            family(s, rng, i, e)
        else:
            set_fiber(s, rng, i, e)
        return [e]
    return {"name": f"?Internal{step}@CEntity@@AEAAXXZ", "ret": "void",
            "inputs": es.scene(build, 48, random.Random()),
            "fakes": es.FAKES | FIBER | ON_ENTITY | {"?SetEventName@CBaseEvent@@QEAAXPEBD@Z": set_name}}


CASES.extend(phase(step) for step in ("InitStep1", "FinalizeStep1", "FinalizeStep2"))


# The scalar ABI uses 0 for destruction in place and 1 for scalar delete. Array deletion is a different ABI.
def destroy(cls):
    def build(s, rng, i):
        w = s.w
        refs = (1, 2, 7)[i % 3]
        if cls == "CEntity":
            # The scene normally keeps extra data at -8. A deleted object must start at its allocation.
            source = entity(s, rng, es.INITIALIZED, es.LOOKUP, es.LOADED, refs=refs)
            pools(s, rng, i, source)
            obj = w.alloc(w.read(source, 0xC0))
            w.u64(s.handle(obj) + 0x10, obj)
        elif cls == "CBaseEntity":
            obj = w.alloc(0x20)
            ident = rng.getrandbits(63)
            w.u64(obj + 8, ident)
            w.u64(obj + 0x18, s.proxy(ident, obj, refs))
            if i & 2:
                text = w.string("entity")
                w.u32(text, 1 + (i >> 2 & 1))
                w.u64(obj + 0x10, text)
        elif cls == "CEntityComponent":
            obj = w.alloc(rng.randbytes(0x18))
            w.u64(obj + 8, s.proxy(i, refs=refs))
        elif cls == "CEntityFinalizeEvent":
            obj = s.event("CEntityFinalizeEvent")
            w.u64(obj + 0x20, s.proxy(i, refs=refs))
        else:
            obj = w.alloc(rng.randbytes(0x50))
        return [obj, i & 1]

    fakes = es.FAKES | FIBER | ON_ENTITY
    if cls == "CEntityResContainer":
        fakes["??1CResourceContainer@@UEAA@XZ"] = spy("~CResourceContainer", "p")
    return {"name": f"??_G{cls}@@UEAAPEAXI@Z", "ret": "ptr", "fakes": fakes,
            "inputs": es.scene(build, 24, random.Random()), "note": "Scalar deleting destructor, modes 0 and 1"}


CASES.extend(destroy(cls) for cls in ("CBaseEntity", "CEntity", "CEntityComponent", "CEntityFinalizeEvent",
                                      "CEntityResContainer"))


def signal(method, name, guard):
    func = f"?{method}@CWeaponFireBulletStrategy@@UEAAAEBVCStringID@@PEAVCPawn@@@Z"

    def inputs(warm, pawn):
        def setup(w):
            w.u32(w.va(f"?$S{guard}@?1?{func}@4IA"), int(warm))
            w.u32(w.va(f"?{name}@?1?{func}@4V3@B"), 0xDEADBEEF)
            return [w.alloc(0x80), w.alloc(0x100) if pawn else 0]
        return setup
    return {"name": func, "ret": "ptr", "inputs": [inputs(a, b) for a in (0, 1) for b in (0, 1)]}


CASES += [signal("GetUseSignal", "fire_bullet", 37),
          signal("GetNoUseWhenRunningSignal", "sprint_to_fire", 38)]
