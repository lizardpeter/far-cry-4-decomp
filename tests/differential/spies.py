"""Stand-ins for functions that only have to be called: each call and its arguments are recorded, in order."""
import struct

CODE = 0x1819A4300  # addresses for made-up virtual functions: inside the original's code, but nothing runs there


def spy(name, spec="", result=0):
    """A fake that records `name` and its arguments. `spec` has a letter for each: p pointer, u 32 bits, b a bool,
    f a float, . one that isn't looked at. `result`: a value, or fn(regs)."""
    def fake(r):
        got = [name]
        for i, kind in enumerate(spec):
            if kind == "p":
                got.append(r.m.canon(r.arg(i)))
            elif kind == "u":
                got.append(r.arg(i) & 0xFFFFFFFF)
            elif kind == "b":
                got.append(r.arg(i) & 0xFF)
            elif kind == "f":
                got.append(struct.pack("<f", r.f32(i)))
        r.m.calls.append(tuple(got))
        return result(r) if callable(result) else result
    return fake


class Vtables:
    """Objects with virtual functions, each a spy."""

    def __init__(self):
        self.fakes, self.count = {}, 0

    def table(self, name, slots):
        """{slot: (spec, result)} -> the vtable's bytes; its functions go to `fakes`"""
        out = []
        for i in range(max(slots) + 1):
            va = 0
            if i in slots:
                va = CODE + self.count
                self.count += 1
                self.fakes[va] = spy(f"{name}[{i}]", *slots[i])
            out.append(va)
        return struct.pack(f"<{len(out)}Q", *out)


def instance(cls, access="1", base=None):
    """The decorated name of a singleton's ms_instance"""
    return f"?ms_instance@{base or cls}@@{access}PEAV1@EA"
