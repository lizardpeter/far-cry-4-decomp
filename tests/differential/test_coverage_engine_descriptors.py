"""Static descriptor layouts, registration at startup and vector cleanup at exit."""
import struct

from spies import spy


def descriptor_state(name, count, external=False):
    def setup(w):
        entries = [struct.pack("<Q", w.alloc(0x20)) for _ in range(count)]
        desc = w.va(name)
        w.write(desc, w.vector(entries, count + 3 if count else 0))
        if external:
            w.u32(desc + 12, ((count + 3) << 6) | 1)
        w.u32(desc + 0x1C, 0x17)
        return []
    return setup


CASES, DATA = [], []
CLASSES = (
    "CCrashHandlerConfig", "CBloombergConfig", "CAlternateBloombergServerConfig", "CEngineServicesConfig",
    "CNomadConfigObject", "CNomadDbObject", "CNomadDbObject32", "CNomadDbObjectGenId", "CNomadDbObjectNamed",
    "CEntityComponent", "CEntity", "CBaseEntity", "?$CNomadDbObjectSeqId@E", "?$CNomadDbObjectSeqId@G",
)
for cls in CLASSES:
    desc = f"?ms_descriptor@{cls}@@1VCNomadObjectDescriptorBSS@@A"
    DATA.append({"name": desc, "size": 0x20})
    if cls.startswith("?$"):
        # Template static initializers get their own callable exports.
        CASES.append({"name": f"??__E{desc}@@YAXXZ", "ret": "void", "fakes": {"atexit": spy("atexit", "p")},
                      "inputs": [[], descriptor_state(desc, 4)]})
    CASES.append({"name": f"??__F{desc}@@YAXXZ", "ret": "void",
                  "inputs": [[]] + [descriptor_state(desc, n, ext) for n in (1, 2, 7, 32) for ext in (False, True)]})
