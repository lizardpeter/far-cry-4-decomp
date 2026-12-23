"""code/engineservices/nomaddb"""
import random
import struct

from nomad_fakes import FAKES, crc, log, member, node_block, xml_ref

rng = random.Random(21)
MAP = "V?$ndHashMap@_KPEAVCNomadDbObject@@V?$NomadDefaultHashFunctor@_K@@VndHashMapContainerInterface@@$03V?$TagMarker@$0A@@Gear@@@@"
OBJECT, ID = "VCNomadDbObject@@", "VCStringID@@"
CALLBACK = "V?$CSimpleCallback2@XW4ELibraryOperation@CNomadDb@@PEBVCNomadDbObject@@@@"
INSTANCE = "?ms_instance@CNomadDb@@1PEAV1@EA"
NAMES = ["", "a", "SomeWeapon", "Default", "vehicle_car", "x" * 40]
KEYS = [0, 1, 7, 0xDEADBEEF, 0xFFFFFFFF, 2**64 - 1, 1 << 40, 0x80000001, 0x1DEADBEEF]


def bucket(key, count):
    v = (key ^ 0xDEADBEEF) & 0xFFFFFFFF
    v -= (v >> 31) << 32
    high = int(v / 127773)
    return ((16807 * (v - high * 127773) - 2836 * high) & 0xFFFFFFFF) % count


def hash_map(w, items, count=8, key_format="<Q"):
    """An ndHashMap's 0x20 bytes over (key, value bytes) pairs. Without items there are no buckets yet."""
    if not items:
        return struct.pack("<IIIIQQ", 0, 0, 8, 0, 0, 0)
    chains = [0] * count
    for key, value in items:
        slot = bucket(key, count)
        chains[slot] = w.alloc(struct.pack("<Q", chains[slot]) + struct.pack(key_format, key).ljust(8, b"\0") + value)
    table = w.alloc(b"".join(struct.pack("<Q", c) for c in chains) + b"\xFF" * 8)  # -1 ends the table for iteration
    return struct.pack("<IIIIQQ", 0, len(items), count, 0, table, 0)


def library(w, objects):
    return hash_map(w, [(k, struct.pack("<Q", o)) for k, o in objects], rng.choice((1, 5, 8, 13)))


CREATOR = "?GetSingleObject@CNomadDbObject@@QEBA_NXZ"  # any function's address: calls to it are replaced


def created(r):
    va = r.alloc(0x28)
    r.write(va, struct.pack("<QI", 0, 0xA0000005))
    log(r, "creator")
    return va


def type_object(w, objects, kind, invalid, singles=()):
    """A CNomadDb::SType."""
    single = hash_map(w, [(n, struct.pack("<QQ", 0, o)) for n, o in singles], 8, "<I")
    return (struct.pack("<QQII", w.va(CREATOR), 0, kind, 0) + single + library(w, objects)
            + struct.pack("<QQQQ", 0, invalid, w.string("prefix"), w.string(None)))


def callback(w, bound):
    """A callback on a replaced function, bound to a plain object."""
    return struct.pack("<QQ", bound, w.va(CALLED))


CALLED = "?SetSingleObject@CNomadDbObject@@QEAAX_N@Z"


def called(r):
    log(r, "callback", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2))


def refresh_called(r):
    log(r, "refresh", r.arg(0), r.arg(1))


def database(w, seed):
    """A CNomadDb with some types; returns (its address, the types' names, object addresses)."""
    names = ["WeaponDB", "VehicleDB", "Settings", "Many", "Empty"][:1 + seed % 5]
    objects = [w.alloc(struct.pack("<QIIIIQ", 0, 1, 0, crc(n), 0, 0)) for n in ("a", "b", "c", "d", "e", "f")]
    types, temps, watched = [], [], []
    for i, name in enumerate(names):
        keys = rng.sample(KEYS, rng.randrange(1, 6)) if name != "Empty" else []
        singles = [(crc(n), rng.choice(objects)) for n in rng.sample(["Default", "a", "SomeWeapon"], rng.randrange(4))]
        types.append((crc(name), type_object(w, [(k, rng.choice(objects)) for k in keys], (1, 1, 0, 2, 1)[i],
                                             rng.choice(KEYS), singles)))
        if rng.random() < 0.7:
            temps.append((crc(name), library(w, [(k, rng.choice(objects)) for k in rng.sample(KEYS, rng.randrange(1, 4))])))
        if rng.random() < 0.8:
            items = [callback(w, w.alloc(8) if j else 0x40) for j in range(rng.randrange(1, 4))]
            watched.append((crc(name), w.vector(items, len(items) + rng.randrange(2))))
    refresh = w.vector([callback(w, w.alloc(8)) for _ in range(rng.randrange(4))])
    db = w.alloc(struct.pack("<Q", w.va("??_7CNomadDb@@6B@")) + hash_map(w, types, rng.choice((3, 8)), "<I")
                 + hash_map(w, temps, 8, "<I") + hash_map(w, watched, 8, "<I") + refresh
                 + struct.pack("<II", crc("Default"), 0) + bytes(16))
    w.u64(w.va(INSTANCE), db)
    return db, names, objects


def type_id(w, names):
    return w.alloc(struct.pack("<I", crc(rng.choice(names + ["NoSuchType"]))))


def db_case(arguments, count=60):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            db, names, objects = database(w, seed)
            return [db, *arguments(w, names, objects)]
        return setup
    return [inputs(i) for i in range(count)]


def some_key():
    return rng.choice(KEYS)


def existing_callback(w, names, objects):
    """One that is registered, or another."""
    db = w.m.u64(w.va(INSTANCE))
    table, n = w.m.u64(db + 0x58), struct.unpack("<I", w.read(db + 0x50, 4))[0]
    found = []
    for i in range(n if table else 0):
        node = w.m.u64(table + 8 * i)
        while node:
            data, size = struct.unpack("<QI", w.read(node + 0x10, 12))
            found += [(w.read(node + 8, 4), w.read(data + 16 * j, 16)) for j in range(size)]
            node = w.m.u64(node)
    if found and rng.random() < 0.8:
        name, bound = rng.choice(found)
        if rng.random() < 0.2:
            bound = bound[:8] + bytes(8)
        return [w.alloc(name), w.alloc(bound)]
    return [type_id(w, names), w.alloc(callback(w, 0x40))]


FN = {CREATOR: created, CALLED: called}
CASES = [
    {"name": "??0CNomadDb@@IEAA@XZ", "ret": "ptr", "inputs": [lambda w: [w.alloc(bytes(0x90))]]},
    {"name": f"?GenRecoverSingleObject@CNomadDb@@AEBAPEA{OBJECT}{ID}0@Z", "ret": "ptr", "inputs": db_case(
        lambda w, n, o: [type_id(w, n), w.alloc(struct.pack("<I", rng.choice(
            [0xFFFFFFFF, crc("Default"), crc("a"), crc("SomeWeapon"), 5])))])},
    {"name": f"?FindLibraryObject@CNomadDb@@AEBAPEA{OBJECT}{ID}_K@Z", "ret": "ptr",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), some_key()], 150)},
    {"name": f"?GenRecoverLibraryObject@CNomadDb@@AEBAPEA{OBJECT}{ID}_K@Z", "ret": "ptr",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), some_key()])},
    {"name": f"?MoveLibraryObject@CNomadDb@@QEAAX{ID}_K1@Z", "ret": "void",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), some_key(), some_key()], 150), "fakes": FN},
    {"name": f"?GenRecoverTempLibraryObject@CNomadDb@@AEAAPEA{OBJECT}{ID}_K@Z", "ret": "ptr",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), some_key()], 150), "fakes": FN},
    {"name": f"?RecoverTempLibraryObjectKey@CNomadDb@@QEBA_N{ID}PEB{OBJECT}AEA_K@Z", "ret": "bool",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), rng.choice(o), w.alloc(8)], 100)},
    {"name": f"?RegisterLibraryCallback@CNomadDb@@QEAAX{ID}AEB{CALLBACK}@Z", "ret": "void",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), w.alloc(callback(w, 0x40))])},
    {"name": f"?UnregisterLibraryCallback@CNomadDb@@QEAAX{ID}AEB{CALLBACK}@Z", "ret": "void",
     "inputs": db_case(existing_callback, 100)},
    {"name": f"?CallLibraryCallback@CNomadDb@@QEAAX{ID}W4ELibraryOperation@1@PEB{OBJECT}@Z", "ret": "void",
     "inputs": db_case(lambda w, n, o: [type_id(w, n), rng.randrange(4), rng.choice(o)]), "fakes": FN},
    {"name": "?RefreshLibrary@CNomadDb@@QEAAXPEBD@Z", "ret": "void",
     "inputs": db_case(lambda w, n, o: [w.cstr("WeaponDB")]), "fakes": {CALLED: refresh_called}},
]


def create_library(seed):
    def setup(w):
        rng.seed(seed)
        db, names, objects = database(w, seed)
        name = rng.choice(names)
        data = type_object(w, [(k, rng.choice(objects)) for k in rng.sample(KEYS, seed % 4)], 1, rng.choice(KEYS))
        return [db, w.alloc(data), w.alloc(struct.pack("<I", crc(name))), some_key(),
                rng.choice(objects) if rng.random() < 0.5 else 0]
    return setup


def registered(result):
    def model(r):
        log(r, "GenRegisterLibrary", r.arg(0), r.arg(1) & 0xFFFFFFFF, *(r.arg(i) for i in range(2, 8)))
        return result
    return model


REGISTER = (f"?GenRegisterLibrary@CNomadDb@@AEAAPEAUSType@1@W4EType@1@P6APEA{OBJECT}XZPEBD22_KP6A_NAEB{MAP}"
            "W4eValidatorType@1@@Z@Z")
LOAD = "?LoadSingleLibrary_Internal@CNomadDb@@AEAAXAEAUSType@1@PEBD@Z"
UNREGISTER = "?GenUnregisterSingleLibrary@CNomadDb@@AEAAXW4EType@1@PEBD@Z"
CASES += [
    {"name": f"?CreateLibraryObject_Internal@CNomadDb@@AEAAPEA{OBJECT}AEAUSType@1@{ID}_KPEAV2@@Z", "ret": "ptr",
     "inputs": [create_library(i) for i in range(200)], "fakes": FN},
    {"name": f"?RegisterSingleLibrary@CNomadDb@@QEAAXP6APEA{OBJECT}XZPEBD11_KP6A_NAEB{MAP}W4eValidatorType@1@@Z@Z",
     "ret": "void", "inputs": [[0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700], [1, 2, 3, 4, 5, 6, 0]],
     "fakes": {REGISTER: lambda r: registered(0x900 if r.arg(0) == 0x100 else 0)(r)}, "observe": {LOAD: 3}},
    {"name": "?UnregisterSingleLibrary@CNomadDb@@QEAAXPEBD@Z", "ret": "void", "inputs": [[0x100, 0x200]],
     "fakes": {UNREGISTER: lambda r: log(r, r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2))}},
]
# the library loader itself isn't run
CASES[-2]["fakes"][LOAD] = lambda r: 0


# --- CNomadSelection
def selection(seed):
    """A CNomadSelection, and a type it has or hasn't."""
    names = ["Weapons", "Teams", "Maps", "Modes"][:seed % 5]
    items = []
    for name in names:
        values = [struct.pack("<I", crc(v)) for v in rng.sample(NAMES, rng.randrange(5))]
        items.append((name, values))
    return items


def selected(kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            items = selection(seed)
            data = [(crc(n), struct.pack("<QQ", 0x1000, 0x2000) + w.vector(v or [], len(v) + rng.randrange(3)))
                    for n, v in items]
            s = w.alloc(struct.pack("<Q", 0) + hash_map(w, data, rng.choice((2, 8)), "<I"))
            name = rng.choice(["Weapons", "Teams", "Maps", "Modes"])
            args = [s, w.alloc(struct.pack("<I", crc(name)))]
            if kind == "text":
                args.append(w.cstr("text"))
            elif kind == "value":
                args.append(w.alloc(struct.pack("<I", crc(rng.choice(NAMES)))))
            return args
        return setup
    return [inputs(i) for i in range(80)]


SELECTION = "@CNomadSelection@@QEAAXAEBVCStringID@@"
CASES += [
    {"name": "??0CNomadSelection@@IEAA@XZ", "ret": "ptr", "inputs": [lambda w: [w.alloc(b"\xCD" * 0x28)]]},
    {"name": f"?RegisterSelection{SELECTION}PEBD@Z", "ret": "void", "inputs": selected("text")},
    {"name": f"?RegisterSelectionUnlistedError{SELECTION}PEBD@Z", "ret": "void", "inputs": selected("text")},
    {"name": f"?AddSelection{SELECTION}0@Z", "ret": "void", "inputs": selected("value")},
    {"name": f"?RemoveSelection{SELECTION}0@Z", "ret": "void", "inputs": selected("value")},
    {"name": f"?Clear{SELECTION}@Z", "ret": "void", "inputs": selected("")},
]


# --- the object classes
def an_object(w, vtable, size=0x28, text_at=None, name_at=None):
    data = bytearray(rng.randbytes(size))
    data[:8] = struct.pack("<Q", w.va(vtable))
    if text_at:
        data[text_at:text_at + 8] = struct.pack("<Q", w.string(rng.choice(NAMES + [None])))
    if name_at:
        data[name_at:name_at + 4] = struct.pack("<I", rng.choice([0xFFFFFFFF, crc("a"), crc("SomeWeapon"), 0]))
    return w.alloc(data)


def object_case(vtable, *arguments, **where):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            return [an_object(w, vtable, **where), *(a(w) for a in arguments)]
        return setup
    return [inputs(i) for i in range(40)]


def out(w):
    return w.alloc(8)


def text(w):
    return w.cstr(rng.choice(NAMES))


def key64(w):
    return rng.choice([rng.getrandbits(64), 0xFFFFFFFF, 3])


BASE, NAMED, GENERATED = ("??_7CNomadDbObject@@6B@", "??_7CNomadDbObjectNamed@@6B@", "??_7CNomadDbObjectGenId@@6B@")
IN_NAMED = {"text_at": 0x18, "name_at": 0x20}
STRING = "?AV?$ndStringBase@D@@XZ"
CASES += [
    {"name": "?GetSingleObject@CNomadDbObject@@QEBA_NXZ", "ret": "bool", "inputs": object_case(BASE)},
    {"name": "?SetSingleObject@CNomadDbObject@@QEAAX_N@Z", "ret": "void",
     "inputs": object_case(BASE, lambda w: rng.randrange(2))},
    {"name": "?GetCanBeShared@CNomadDbObject@@QEBA_NXZ", "ret": "bool", "inputs": object_case(BASE)},
    {"name": "?SetCanBeShared@CNomadDbObject@@QEAAX_N@Z", "ret": "void",
     "inputs": object_case(BASE, lambda w: rng.randrange(2))},
    {"name": "?GetTypeId@CNomadDbObject@@UEBA?AVCStringID@@XZ", "ret": "ptr", "inputs": object_case(BASE, out)},
    {"name": f"?GetName@CNomadDbObjectNamed@@UEBA{STRING}", "ret": "ptr",
     "inputs": object_case(NAMED, out, **IN_NAMED)},
    {"name": "?GetKey@CNomadDbObjectNamed@@UEBA_KXZ", "ret": "u64", "inputs": object_case(NAMED, **IN_NAMED)},
    {"name": "?SetKey@CNomadDbObjectNamed@@UEAAX_K@Z", "ret": "void", "inputs": object_case(NAMED, key64, **IN_NAMED)},
    {"name": "?GetTypeId@CNomadDbObjectNamed@@UEBA?AVCStringID@@XZ", "ret": "ptr", "inputs": object_case(NAMED, out)},
    {"name": "?GenerateKeyFromName@CNomadDbObjectNamed@@MEBA_KVCStringID@@@Z", "ret": "u64",
     "inputs": object_case(NAMED, lambda w: w.alloc(rng.randbytes(4)))},
    {"name": "?PostLoad_LegacyDataConversion@CNomadDbObjectNamed@@AEAAXXZ", "ret": "void",
     "inputs": object_case(NAMED, **IN_NAMED)},
    {"name": f"?GetName@CNomadDbObjectGenId@@UEBA{STRING}", "ret": "ptr",
     "inputs": object_case(GENERATED, out, text_at=0x20)},
    {"name": "?GetKey@CNomadDbObjectGenId@@UEBA_KXZ", "ret": "u64", "inputs": object_case(GENERATED)},
    {"name": "?SetKey@CNomadDbObjectGenId@@UEAAX_K@Z", "ret": "void", "inputs": object_case(GENERATED, key64)},
    {"name": "?SetName@CNomadDbObjectGenId@@UEAAXPEBD@Z", "ret": "void",
     "inputs": object_case(GENERATED, text, text_at=0x20)},
]


def renamed(seed):
    def setup(w):
        rng.seed(seed)
        w.u64(w.va(INSTANCE), w.alloc(0x90))
        return [an_object(w, NAMED, **IN_NAMED), text(w)]
    return setup


def moved(r):
    log(r, "MoveLibraryObject", r.arg(0), r.read(r.arg(1), 4), r.arg(2), r.arg(3))


CASES.append({"name": "?SetName@CNomadDbObjectNamed@@UEAAXPEBD@Z", "ret": "void",
              "inputs": [renamed(i) for i in range(60)],
              "fakes": {f"?MoveLibraryObject@CNomadDb@@QEAAX{ID}_K1@Z": moved}})

for code, size in (("E", 1), ("G", 2)):
    SEQ = f"@?$CNomadDbObjectSeqId@{code}@@"
    TABLE = f"??_7?$CNomadDbObjectSeqId@{code}@@6B@"
    LAST = (1 << 8 * size) - 1

    def numbered(seed, size=size, table=TABLE, last=LAST):
        """An object with or without a key, and the library its type has."""
        def setup(w):
            rng.seed(seed)
            top = rng.choice([5, 9, last - 2, last - 1, last]) if seed % 3 else 4
            others = []
            for i in range(rng.randrange(6)):
                o = bytearray(0x20)
                o[0x18:0x18 + size] = min(rng.randrange(top + 1) if i else top, last).to_bytes(size, "little")
                others.append((i * 7 + 1, w.alloc(o)))
            data = type_object(w, others, 1, 0)
            w.u64(w.va(INSTANCE), w.alloc(bytes(8) + hash_map(w, [(crc("Things"), data)], 8, "<I") + bytes(0x70)))
            this = bytearray(rng.randbytes(0x20))
            this[:8], this[0x10:0x14] = struct.pack("<Q", w.va(table)), struct.pack("<I", crc("Things"))
            if seed % 4:
                this[0x18:0x18 + size] = b"\xFF" * size
            return [w.alloc(this), text(w)]
        return setup

    CASES += [
        {"name": f"?SetName{SEQ}UEAAXPEBD@Z", "ret": "void", "inputs": [numbered(i) for i in range(80)]},
        {"name": f"?GetName{SEQ}UEBA{STRING}", "ret": "ptr", "inputs": object_case(TABLE, out, size=0x20)},
        {"name": f"?GetKey{SEQ}UEBA_KXZ", "ret": "u64", "inputs": object_case(TABLE, size=0x20)},
        {"name": f"?SetKey{SEQ}UEAAX_K@Z", "ret": "void", "inputs": object_case(TABLE, key64, size=0x20)},
        {"name": f"?IsValid{SEQ}UEBA_NXZ", "ret": "bool", "inputs": [
            (lambda w, v=v, t=TABLE, s=size: [w.alloc(struct.pack("<QQQ", w.va(t), 0, 0) + v.to_bytes(s, "little") + bytes(7))])
            for v in (0, 1, LAST - 1, LAST)]},
    ]


# --- registration: a class's list is built on first use, the parents' before it
for name in ("CNomadDbObject", "CNomadDbObject32", "CNomadDbObjectNamed", "CNomadDbObjectGenId",
             "?$CNomadDbObjectSeqId@E", "?$CNomadDbObjectSeqId@G"):
    def cases(this, name=name):
        d = f"?ms_descriptor@{name}@@1VCNomadObjectDescriptorBSS@@A"

        def fresh(w):
            return [w.alloc(8)] if this else []

        def done(w):
            w.write(w.va(d) + 0x10, b"\1")
            return fresh(w)

        def parent_done(w):
            w.write(w.va("?ms_descriptor@CNomadDbObject@@1VCNomadObjectDescriptorBSS@@A"),
                    w.vector([struct.pack("<Q", w.alloc(8))] * 3) + b"\1")
            return fresh(w)
        return [fresh, done, parent_done]
    CASES.append({"name": f"?RegisterProperties@{name}@@SAXXZ", "ret": "void", "inputs": cases(False)})
    if name != "CNomadDbObject32":
        CASES.append({"name": f"?GetDescriptor@{name}@@UEBAAEBVCNomadObjectDescriptor@@XZ", "ret": "ptr",
                      "inputs": cases(True)})
    if "$" not in name:
        info = "PEBUSHierarchyInfo@CDynamicType@@XZ"
        CASES.append({"name": f"?GetClassHierarchyInfo@{name}@@SA{info}", "ret": "ptr", "inputs": [[]]})
        if name != "CNomadDbObject32":
            CASES.append({"name": f"?GetHierarchyInfo@{name}@@UEBA{info}", "ret": "ptr", "inputs": [[0]]})


# --- the members these classes register
def virtual(vtable, flags, getter, setter, kind):
    def inputs(seed):
        def setup(w):
            rng.seed(seed)
            m = member(w, vtable, rng.choice(["hidKey", "bCanBeShared", "b5", "z"]), flags,
                       struct.pack("<QQQ", 0, w.va(setter), w.va(getter)))
            this = an_object(w, NAMED, **IN_NAMED)
            last = {"node": lambda: node_block(w, "node"), "xml": lambda: xml_ref(w),
                    "value": lambda: w.alloc(bytes([rng.randrange(2)]) + rng.randbytes(7))}
            return [m, this] + ([last[kind]()] if kind else [])
        return setup
    return [inputs(i) for i in range(24)]


O, N = "VCNomadObject@@", "VISerializableNode@@"
for owner, value, flags, code, pair in (
        ("CNomadDbObject", "_N", 3, "$02", ("?GetCanBeShared@CNomadDbObject@@QEBA_NXZ",
                                            "?SetCanBeShared@CNomadDbObject@@QEAAX_N@Z")),
        ("CNomadDbObjectNamed", "_K", 2, "$01", ("?GetKey@CNomadDbObjectNamed@@UEBA_KXZ",
                                                 "?SetKey@CNomadDbObjectNamed@@UEAAX_K@Z"))):
    M = f"?$CVirtualMember@V{owner}@@{value}U?$GenericTypeHandler@{value}@@{code}@@"
    for method, signature, kind in (
            ("Load", f"UEAAXPEA{O}PEB{N}@Z", "node"), ("Save", f"UEAAXPEB{O}PEA{N}@Z", "node"),
            ("LoadState", f"UEAAXPEA{O}PEB{N}@Z", "node"), ("SaveState", f"UEAAXPEB{O}PEA{N}@Z", "node"),
            ("GetUiInfo", f"UEAAXPEB{O}AEBVXmlNodeRef@@@Z", "xml"), ("SetValue", f"UEAAXPEB{O}PEBX@Z", "value"),
            ("GetValue", f"UEAAXPEB{O}PEAX@Z", "value")):
        CASES.append({"name": f"?{method}@{M}{signature}", "ret": "void",
                      "inputs": virtual(f"??_7{M}6B@", flags, *pair, kind), "fakes": FAKES})
    CASES.append({"name": f"?GetUiWrapper@{M}UEAAPEAUUiGenericType@@XZ", "ret": "ptr",
                  "inputs": virtual(f"??_7{M}6B@", flags, *pair, "")})


def event(seed):
    def setup(w):
        rng.seed(seed)
        vtable = "??_7?$CSerializationEvent@VCNomadDbObjectNamed@@$00@@6B@"
        m = member(w, vtable, "SerializationEvent", 1,
                   struct.pack("<Q", w.va("?PostLoad_LegacyDataConversion@CNomadDbObjectNamed@@AEAAXXZ")))
        return [m, an_object(w, NAMED, **IN_NAMED), 0]
    return setup


CASES.append({"name": f"?Load@?$CSerializationEvent@VCNomadDbObjectNamed@@$00@@UEAAXPEA{O}PEB{N}@Z", "ret": "void",
              "inputs": [event(i) for i in range(12)]})
