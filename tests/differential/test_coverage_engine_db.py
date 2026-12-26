"""Nomad database virtual dispatch and ownership."""
import random
import struct

from spies import Vtables, spy
from test_engineservices_nomaddb import MAP, crc, db_case, hash_map, rng, selected

CASES = []
KEYS = [0, 1, 0xFFFFFFFF, 0x100000000, 0x8000000000000000, 0xFFFFFFFFFFFFFFFF]
VT = Vtables()
# The compiler emits virtual member-pointer thunks for GetKey (slot 6) and SetKey (slot 7).
# Vary the target table too, so a direct call cannot stand in for dispatch.
TABLES = [VT.table(name, {6: ("p", lambda r: r.m.u64(r.arg(0) + 8)),
                          7: ("pp", lambda r: r.write(r.arg(0) + 8, struct.pack("<Q", r.arg(1))))})
          for name in ("first", "second")]


def key_thunk(seed, setter):
    def setup(w):
        rng = random.Random(seed)
        key = KEYS[seed] if seed < len(KEYS) else rng.getrandbits(64)
        obj = w.alloc(struct.pack("<QQ", w.alloc(TABLES[seed & 1]), rng.getrandbits(64) if setter else key))
        return [obj, key] if setter else [obj]
    return setup


for slot, setter in (("BDA", False), ("BDI", True)):
    CASES.append({"name": f"??_9CNomadDbObjectNamed@@${slot}@AA",
                  "ret": "void" if setter else "u64", "fakes": VT.fakes,
                  "inputs": [key_thunk(i, setter) for i in range(40)]})


def delete_selection(case, mode):
    def setup(w):
        obj, _ = case(w)
        return [obj, mode]
    return setup


SCALAR = "Scalar deleting destructor, modes 0 and 1"
CASES += [
    {"name": "??_GCNomadSelection@@MEAAPEAXI@Z", "ret": "ptr", "note": SCALAR,
     "inputs": [delete_selection(case, mode) for case in selected("")[:32] for mode in (0, 1)]},
    {"name": "??_GCNomadDb@@MEAAPEAXI@Z", "ret": "ptr", "note": SCALAR,
     "inputs": [lambda w, mode=mode: [w.alloc(0x90), mode] for mode in (0, 1)],
     "fakes": {"??1CNomadDb@@MEAA@XZ": spy("~CNomadDb", "p")}},
]


GET_LIB = f"?GetLibMap@CNomadDb@@QEBAAEB{MAP}VCStringID@@@Z"
EMPTY = f"?emptyMap@?6?{GET_LIB}@4V3@A"
GUARD = f"?$S2@?6?{GET_LIB}@4IA"


def lookup(warm, missing):
    def args(w, names, objects):
        if warm:
            w.u32(w.va(GUARD), 1)
            w.write(w.va(EMPTY), hash_map(w, [(123, struct.pack("<Q", objects[0]))]))
        name = "not registered" if missing else rng.choice(names)
        return [w.alloc(struct.pack("<I", crc(name)))]
    return db_case(args, 24)


def absent(w):
    return [w.alloc(0x90), w.alloc(4)]


LOOKUPS = [setup for warm in (False, True) for missing in (False, True) for setup in lookup(warm, missing)]
CASES.append({"name": GET_LIB, "ret": "ptr", "inputs": [absent] + LOOKUPS,
              "fakes": {"atexit": spy("atexit", "p")}})


def library_cleanup(count, buckets):
    def setup(w):
        items = [(i, struct.pack("<Q", w.alloc(0x28))) for i in range(count)]
        w.write(w.va(EMPTY), hash_map(w, items, buckets))
        return []
    return setup


CASES.append({"name": f"??__FemptyMap@?6?{GET_LIB}@YAXXZ", "ret": "void",
              "inputs": [library_cleanup(n, b) for n in (0, 1, 4, 15) for b in (1, 3, 8)]})


for kind in "EG":
    cls = f"?$CNomadDbObjectSeqId@{kind}"
    typename = f"?typeName@?1??GetClassTypeName@{cls}@@SAPEBDXZ@4VCDynamicTypeAutoFreeChar@@A"

    def type_exit(w, name=typename):
        w.u64(w.va(name), w.cstr("class name"))
        return []

    CASES.append({"name": f"??__FtypeName@?1??GetClassTypeName@{cls}@@SAPEBDXZ@YAXXZ", "ret": "void",
                  "inputs": [[], type_exit]})
