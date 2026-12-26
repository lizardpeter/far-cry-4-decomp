"""Exercise both metadata entry points with cold, inherited and already populated caches."""
import re
import struct
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / "src/code/core/basic/typehierarchies.cpp"
SET_ID = "?SetContent@CStringID@@AEAAXPEBD_N1@Z"


def getter(name):
    return f"?GetClassHierarchyInfo@{name}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ"


def info(name, level):
    return f"?sm_HierarchyInfo@?1?{getter(name)}@4U?$SHierarchyInfoDecl@$0{level - 1}@4@A"


def inputs(name, parent, level, member):
    def setup(w, cached):
        # Distinct, noncanonical IDs expose a skipped copy or reversed order.
        if cached:
            owner, count = (parent, level - 1) if cached == 1 else (name, level)
            ids = [0xD00D0041 + 0x117 * i for i in range(count)]
            w.write(w.va(info(owner, count)), struct.pack(f"<QI4x{count}I", w.cstr(owner), count, *ids))
        return [w.alloc(b"\xA5" * 16)] if member else []

    return [lambda w, state=state: setup(w, state) for state in range(3)]


CASES = []
for line in SOURCE.read_text().splitlines():
    if line.startswith(("TYPE_CHILD(", "TYPE_BRANCH(")):
        cls, base, depth = re.match(r"TYPE_\w+\((\w+), (\w+), (\d+)\)", line).groups()
        for member in (False, True):
            symbol = f"?GetHierarchyInfo@{cls}@@UEBAPEBUSHierarchyInfo@CDynamicType@@XZ" if member else getter(cls)
            CASES.append({"name": symbol, "ret": "ptr", "inputs": inputs(cls, base, int(depth), member),
                          "fakes": {"atexit": lambda r: 0}, "observe": {SET_ID: 0, "atexit": 1}})
