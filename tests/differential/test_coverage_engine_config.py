"""Ownership, assignment and property registration for engine settings."""
import random
import struct

from spies import spy

CRASH = "CCrashHandlerConfig"
BLOOM = "CBloombergConfig"
SERVER = "CAlternateBloombergServerConfig"
ENGINE = "CEngineServicesConfig"
UI = "UiNomadConfigObject"
SIZES = {CRASH: 0x48, BLOOM: 0x58, SERVER: 0x30, ENGINE: 0x130, UI: 0x28, "UiGenericType": 8}
STRINGS = {CRASH: range(8, 0x40, 8), BLOOM: (8, 0x30, 0x40), SERVER: (8, 0x10, 0x20)}
CASES = [{"name": f"?Get{kind}FilePath@{ENGINE}@@UEBAPEBDXZ", "ret": "cstr",
          "inputs": [lambda w: [w.alloc(0x130)]]} for kind in ("Default", "Override")]


def settings(w, cls, rng, count):
    """Populate null, sole-owner and shared strings, including those in nested server vectors."""
    data = bytearray(rng.randbytes(SIZES[cls]))
    struct.pack_into("<Q", data, 0, w.va(f"??_7{cls}@@6B@"))
    for offset in STRINGS.get(cls, ()):
        value = w.string(rng.choice([None, "", "sample", "x" * rng.randrange(1, 64)]))
        if value:
            w.u32(value, rng.choice([1, 1, 2, 15]))
        struct.pack_into("<Q", data, offset, value)
    if cls == CRASH:
        data[0x40:0x42] = bytes([rng.randrange(2), rng.randrange(2)])
    if cls == BLOOM:
        data[0x28], data[0x38] = rng.randrange(2), rng.randrange(2)
        servers = [settings(w, SERVER, rng, 0) for _ in range(count)]
        data[0x48:0x58] = w.vector(servers, count + rng.randrange(3) if count else 0)
    return bytes(data)


def release(cls, deleting):
    def inputs(seed):
        def setup(w):
            obj = w.alloc(settings(w, cls, random.Random(seed), (seed // 2) % 5))
            return [obj, seed & 1] if deleting else [obj]
        return setup

    if not deleting:
        return {"name": f"??1{cls}@@UEAA@XZ", "ret": "void", "inputs": [inputs(i) for i in range(40)]}
    case = {"name": f"??_G{cls}@@{'M' if cls == ENGINE else 'U'}EAAPEAXI@Z", "ret": "ptr",
            "inputs": [inputs(i) for i in range(40)], "note": "Scalar deleting destructor, modes 0 and 1"}
    if cls == ENGINE:
        # This wrapper delegates to the original's still-external destructor.
        case["fakes"] = {"??1CEngineServicesConfig@@MEAA@XZ": spy("~CEngineServicesConfig", "p")}
    return case


CASES.append(release(CRASH, False))
CASES.extend(release(cls, True) for cls in SIZES)


def assignment(cls, seed):
    def setup(w):
        rng = random.Random(seed)
        offset = rng.choice([8, 0x10, 0x50])
        member = w.alloc(rng.randbytes(0x30))
        w.u32(member + 0x20, offset)
        parent = w.alloc(rng.randbytes(offset) + settings(w, cls, rng, seed % 5))
        value = parent + offset if seed % 7 == 0 else w.alloc(settings(w, cls, rng, seed // 5 % 5))
        return [member, parent, value]
    return setup


for cls in (CRASH, BLOOM):
    member = f"@?$CGenericMember@V{cls}@@U?$GenericTypeHandler@V{cls}@@@@@@UEAAXPEBVCNomadObject@@"
    observe = {"??4CBloombergConfig@@QEAAAEAV0@AEBV0@@Z": 2} if cls == BLOOM else {}
    for method, pointer in (("SetValue", "PEBX"), ("GetValue", "PEAX")):
        CASES.append({"name": f"?{method}{member}{pointer}@Z", "ret": "void",
                      "inputs": [assignment(cls, i) for i in range(60)], "observe": observe})


def descriptors(instance, state):
    def setup(w):
        if state:
            cls = ENGINE if state == 1 else "CNomadConfigObject"
            desc = w.va(f"?ms_descriptor@{cls}@@1VCNomadObjectDescriptorBSS@@A")
            entries = [struct.pack("<Q", w.alloc(8)) for _ in range(state)]
            w.write(desc, w.vector(entries) + b"\1")
        return [w.alloc(SIZES[ENGINE])] if instance else []
    return setup


for method, result in (("RegisterProperties@CEngineServicesConfig@@SAXXZ", "void"),
                       ("GetDescriptor@CEngineServicesConfig@@UEBAAEBVCNomadObjectDescriptor@@XZ", "ptr")):
    CASES.append({"name": "?" + method, "ret": result,
                  "inputs": [descriptors(result == "ptr", state) for state in (0, 1, 2, 5)]})
