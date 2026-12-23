"""code/core/basic: dynamictype, dynamictypefactory, factorynew; and the inline functions of CNomadObject"""
import random
import struct

from nomad_fakes import FAKES, crc, log, member, node_block

rng = random.Random(23)
INFO = "PEBUSHierarchyInfo@CDynamicType@@XZ"
GET_INFO = f"?GetHierarchyInfo@CNomadObject@@UEBA{INFO}"
ID = "AEBVCStringID@@"
NAMES = ["CNomadObject", "CEntity", "CPawn", "CPlayer", "CWeapon"]


def info(w, depth):
    """An object whose type info is at +8, `depth` classes deep."""
    data = struct.pack("<QII", w.cstr(NAMES[max(depth, 1) - 1]), depth, 0)
    data += b"".join(struct.pack("<I", crc(n)) for n in NAMES[:depth]).ljust(0x40, b"\0")
    return w.alloc(struct.pack("<QQ", w.va("??_7CNomadObject@@6B@"), w.alloc(data)))


TYPED = {GET_INFO: lambda r: r.m.u64(r.arg(0) + 8)}


def factory(w, count):
    """A CDynamicTypeFactory with `count` types."""
    ids = sorted(crc(n) for n in NAMES[:count])
    rows = [struct.pack("<IIIIQ", i, 0, 0, 0, w.va(MAKER)) for i in ids]
    lock = struct.pack("<Q", 0) + bytes(40)
    this = w.alloc(struct.pack("<QQ", w.va("??_7CDynamicTypeFactory@@6B@"), w.va(
        "??_7?$CFactory@VCDynamicType@@VCCritSection@@@@6B@")) + w.vector(rows, count + 1) + lock)
    w.u64(this + 0x20, this + 0x28)
    return this


MAKER = "?GetSingleObject@CNomadDbObject@@QEBA_NXZ"  # any function: calls to it are replaced


def made(r):
    log(r, "create", r.read(r.arg(0), 4))
    return 0x5000


def types(extra=()):
    return [lambda w, n=n, c=c: [factory(w, c), w.alloc(struct.pack("<I", crc(n))), *(w.va(e) for e in extra)]
            for c in range(6) for n in NAMES + ["Missing"]]


BUCKETS = "PEAV?$ndVector@USFactoryBucket@@VCCritSection@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"


def buckets(extra=()):
    def one(name, count, spare):
        def setup(w):
            rows = [struct.pack("<IIQ", crc(n), 0, 0x100 + i) for i, n in enumerate(NAMES[:count])]
            this = w.alloc(bytes(0x30) + w.vector(rows, count + spare) + bytes(8))
            w.u64(this, this + 8)
            return [this, w.alloc(struct.pack("<I", crc(name))), *extra]
        return setup
    return [one(n, c, s) for c in range(6) for n in NAMES + ["Missing"] for s in (0, 2)]


def descriptors(initialized):
    def setup(w):
        parent = w.alloc(w.vector([struct.pack("<Q", w.alloc(8)) for _ in range(3)]) + b"\1" + bytes(7))
        return [w.va(REGISTER), w.alloc(w.vector([]) + bytes([initialized]) + bytes(7)), parent]
    return setup


REGISTER = MAKER


def with_state(seed):
    def setup(w):
        rng.seed(seed)
        members = [struct.pack("<Q", member(w, "??_7?$CGenericMember@KU?$GenericTypeHandler@K@@@@6B@", "m%d" % i,
                                            rng.randrange(32), struct.pack("<IIQ", 8 + 4 * i, 0, 0)))
                   for i in range(seed)]
        d = w.alloc(w.vector(members) + b"\1" + bytes(7))
        this = bytearray(rng.randbytes(0x40))
        this[:8], this[0x38:] = struct.pack("<Q", w.va("??_7CNomadDbObject@@6B@")), struct.pack("<Q", d)
        return [w.alloc(this), node_block(w, "node")]
    return setup


STATE = {**FAKES, "?GetDescriptor@CNomadDbObject@@UEBAAEBVCNomadObjectDescriptor@@XZ":
         lambda r: r.m.u64(r.arg(0) + 0x38)}
D = "AEAVCNomadObjectDescriptor@@"
CASES = [
    {"name": f"?GetObjectTypeId@CDynamicType@@QEBA{ID}XZ", "ret": "ptr",
     "inputs": [lambda w, d=d: [info(w, d)] for d in range(1, 6)], "fakes": TYPED},
    {"name": "?GetObjectTypeName@CDynamicType@@QEBAPEBDXZ", "ret": "ptr",
     "inputs": [lambda w, d=d: [info(w, d)] for d in range(1, 6)], "fakes": TYPED},
    {"name": f"?IsAKindOf@CDynamicType@@QEBA_N{ID}@Z", "ret": "bool", "fakes": TYPED,
     "inputs": [lambda w, d=d, n=n: [info(w, d), w.alloc(struct.pack("<I", crc(n)))]
                for d in range(6) for n in NAMES + ["Missing"]]},
    {"name": "?GenerateString1@@YAPEADPEBD0@Z", "ret": "ptr",
     "inputs": [lambda w, a=a, b=b: [w.cstr(a), w.cstr(b)] for a in ("", "a", "CNomadDbObjectSeqId")
                for b in ("", "b", "unsigned char")]},
    {"name": f"?GetClassHierarchyInfo@CNomadObject@@SA{INFO}", "ret": "ptr", "inputs": [[]]},
    {"name": GET_INFO, "ret": "ptr", "inputs": [[0]]},
    {"name": "??0CDynamicTypeFactory@@IEAA@XZ", "ret": "ptr", "inputs": [lambda w: [w.alloc(b"\xCD" * 0x50)]],
     "observe": {"?Construct@AdaptiveLock@Gear@@AEAAXK@Z": 2}},
    {"name": f"?Register@CDynamicTypeFactory@@QEAA_N{ID}P6APEAVCDynamicType@@0@Z@Z", "ret": "bool",
     "inputs": types([MAKER])},
    {"name": f"?UnRegister@CDynamicTypeFactory@@QEAA_N{ID}@Z", "ret": "bool", "inputs": types()},
    {"name": f"?IsRegistered@CDynamicTypeFactory@@QEAA_N{ID}@Z", "ret": "bool", "inputs": types(),
     "observe": {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": 1, "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": 1}},
    {"name": f"?Create@CDynamicTypeFactory@@QEAAPEAVCDynamicType@@{ID}@Z", "ret": "ptr", "inputs": types(),
     "fakes": {MAKER: made}},
    {"name": f"?FactoryNewUnregisterSub@@YA_N{BUCKETS}{ID}@Z", "ret": "bool", "inputs": buckets(),
     "observe": {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": 1, "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": 1}},
    {"name": f"?FactoryNewRegisterSub@@YA_N{BUCKETS}{ID}PEAX@Z", "ret": "bool", "inputs": buckets([0x9000]),
     "observe": {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": 1, "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": 1}},
    {"name": f"?BeginRegisterProperties@CNomadObject@@SA_NP6AXXZ{D}1@Z", "ret": "bool",
     "inputs": [descriptors(0), descriptors(1)], "fakes": {REGISTER: lambda r: log(r, "the parent's")}},
    {"name": f"?BeginRegisterProperties@CNomadObject@@SA_N{D}@Z", "ret": "bool",
     "inputs": [lambda w, i=i: [w.alloc(w.vector([]) + bytes([i]) + bytes(7))] for i in (0, 1)]},
    {"name": "?LoadState@CNomadObject@@QEAAXPEBVISerializableNode@@@Z", "ret": "void",
     "inputs": [with_state(i) for i in range(8)], "fakes": STATE},
    {"name": "?SaveState@CNomadObject@@QEBAXPEAVISerializableNode@@@Z", "ret": "void",
     "inputs": [with_state(i) for i in range(8)], "fakes": STATE},
]
