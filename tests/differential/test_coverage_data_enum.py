"""CEnumMember copies an entire SEnumValue from its stack, including the unused bytes."""
import random
import struct

from nomad_fakes import member


def append(seed, custom):
    def setup(w):
        rng = random.Random(seed)
        size, spare = seed % 5, seed % 2
        entries = [struct.pack("<QB3xi", w.cstr(f"value{i}"), i % 2, 10 - i) for i in range(size)]
        local = w.vector(entries, size + spare) if size else bytes(16)
        remote = w.alloc(w.vector([struct.pack("<Qi4x", w.cstr("remote"), 64)])) if seed % 4 == 3 else 0
        obj = member(w, "??_7CEnumMember@@6B@", "enumType", 0, local, struct.pack("<Q", remote))
        name = w.cstr(rng.choice(["", "value0", "custom", "x" * 90]))
        value = rng.choice([-2**31, -1, 0, 1, 2**31 - 1, rng.randrange(-5000, 5000)])
        return [obj, name, value] if custom else [obj, name]
    return setup


CASES = [{"name": f"?AddValue@CEnumMember@@QEAAXPEBD{t}@Z", "ret": "void",
          "inputs": [append(i, t == "J") for i in range(40)]} for t in ("", "J")]
