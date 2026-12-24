"""code/engineservices/entity: proxies and handles"""
import random
import struct

from entity_scene import COMPONENT_CLASS, ENTITY_CLASS, FAKES, INVALID, Scene, scene

rng = random.Random(1)
CASES = []
IDS = [INVALID, 0, 1, 2, 9, 0x80000000, 0x8000000123456789, 0x7FFFFFFF00000001, 0xDEADBEEF, 0x2152410E]


def case(name, ret, build, seeds=60, **kw):
    CASES.append({"name": name, "ret": ret, "inputs": scene(build, seeds, rng, **kw.pop("scene", {})), "fakes": FAKES} | kw)


def crowd(s, rng, i):
    """Some IDs with zero to three proxies each, for loaded entities, another of the same ID, and absent ones."""
    ids = rng.sample(IDS[1:], 5)
    for id in ids[:4]:
        e, f = s.w.alloc(0xC8), s.w.alloc(0xC8)
        for _ in range(rng.randrange(1, 4)):
            s.proxy(id, rng.choice([e, e, f, 0]), rng.randrange(1, 4), rng.randrange(2))
    return ids


def pick(s, rng, ids):
    p = rng.choice(s.chains[rng.choice(ids[:4])])
    return p, s.w.m.u64(p), s.w.m.u64(p + 0x10)


def one_proxy(s, rng, i):
    p, _, _ = pick(s, rng, crowd(s, rng, i))
    if i % 3 == 0:
        p = rng.choice([c[0] for k, c in s.chains.items() if k != INVALID])
    return [p]


case("??1CEntityProxy@@QEAA@XZ", "void", lambda s, r, i: one_proxy(s, r, i)
     if i % 6 else [crowd(s, r, i) and s.w.alloc(struct.pack("<QQQQQ", 0x1234567, 1, 0, 0, 0))])
case("?Delete@CEntityProxy@@AEAAXXZ", "void", lambda s, r, i: one_proxy(s, r, i))
case("?GetEntityProxy@CEntityProxy@@SAPEAV1@VEntityId@@@Z", "ptr",
     lambda s, r, i: [r.choice(crowd(s, r, i))])
case("?GetEntityProxy@CEntityProxy@@SAPEAV1@PEAVCBaseEntity@@VEntityId@@@Z", "ptr",
     lambda s, r, i: [s.w.alloc(0xC8) if i % 7 else 0, r.choice(crowd(s, r, i))])
for f in ("OnEntityDestroy", "OnMarkAsGarbage"):
    case(f"?{f}@CEntityProxy@@SAXVEntityId@@PEAVCBaseEntity@@@Z", "void",
         lambda s, r, i: list(pick(s, r, crowd(s, r, i))[1:]) if i % 8 else [INVALID, 0])


def change(s, rng, i):
    ids = crowd(s, rng, i)
    _, old, e = pick(s, rng, ids)
    return [old, rng.choice(ids[4:] * 2 + ids[:4]), e or s.w.alloc(0xC8)]


case("?OnEntityIdChange@CEntityProxy@@SAXVEntityId@@0PEAVCBaseEntity@@@Z", "void", change)


def empty_map(then):
    """Before anything has asked for a proxy: the map is made on demand."""
    def setup(w):
        return then(w)
    return setup


for c in CASES:
    if "GetEntityProxy" in c["name"]:
        c["inputs"].append(empty_map(lambda w: [w.alloc(0xC8), 77]))
    elif "OnEntityIdChange" in c["name"]:  # unknown ID to unknown ID
        c["inputs"].append(empty_map(lambda w: [5, 6, w.alloc(0xC8)]))
CASES.append({"name": "?GetInvalidProxy@CEntityProxy@@SAPEAV1@XZ", "ret": "ptr",
              "inputs": [lambda w: [], lambda w: Scene(w).done() and []]})
CASES.append({"name": "??0CEntityProxy@@AEAA@PEAVCBaseEntity@@VEntityId@@K@Z", "ret": "ptr", "inputs": scene(
    lambda s, r, i: [s.w.alloc(b"\xCD" * 0x28), s.w.alloc(8), r.choice(crowd(s, r, i)), r.randrange(5)], 20, rng)})

# --- handles
H = "@?$TEntityHandle@VCEntity@@@@"


def two(s, rng, i):
    e, f = s.w.alloc(0xC8), s.w.alloc(0xC8)
    proxies = [s.proxy(5, e), s.proxy(5, e), s.proxy(5, f), s.proxy(6, e), s.proxy(5, 0)]
    a = proxies[i % 5]
    b = proxies[i // 5 % 5]
    return [s.w.alloc(struct.pack("<Q", a)), s.w.alloc(struct.pack("<Q", b))]


case("??$?9VCEntity@@@?$TEntityHandle@VCEntity@@@@QEBA_NAEBV0@@Z", "bool", two, 25)


def ready(s, rng, i):
    e = s.entity(5, flags=rng.getrandbits(32) & ~(0x2010 if i % 2 else 0) | (0x208 if i % 2 else 0), awake=rng.randrange(2))
    return [s.w.alloc(struct.pack("<Q", s.handle(e) if i else s.proxy(9)))]


case(f"?IsReady{H}QEBA_NXZ", "bool", ready)


def cast(s, rng, i):
    classes = [ENTITY_CLASS, ENTITY_CLASS + ("CSectorEntity",), ENTITY_CLASS[:2], COMPONENT_CLASS, ENTITY_CLASS[:2] + ("COther",)]
    p = s.proxy(9) if i == 0 else s.handle(s.entity(5, classes=classes[i % 5], refs=rng.randrange(1, 3)))
    return [s.w.alloc(8), s.w.alloc(struct.pack("<Q", p))]


case("??$DynamicCast@VCBaseEntity@@@?$TEntityHandle@VCEntity@@@@SA?AV0@AEBV?$TEntityHandle@VCBaseEntity@@@@@Z", "ptr", cast, 12)
