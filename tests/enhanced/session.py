"""For checks that run a function many times on one state, which `call` puts back after each call."""
import struct

from settings_of import configure


class Session:
    def __init__(self, call):
        class Got(Exception):
            pass

        def grab(w):
            raise Got(w)
        try:
            call(grab)
        except Got as e:
            self.w = e.args[0]
        self.m = self.w.m
        self.m.reset()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.m.reset()

    def run(self, name, args, ret="void", original=False):
        m = self.m
        m.calls = []
        v = m.call(m.vas[name][0] if original else m.recon.exports[name], args, ret)
        return struct.unpack("<f", struct.pack("<I", v))[0] if ret == "float" else v

    def ours(self, name):
        """The address of a variable or function of the enhanced DLL"""
        return self.m.recon.exports[name]

    def setting(self, name, value):
        configure(self.w, **{name: value})

    def f32(self, va, n=1):
        v = struct.unpack(f"<{n}f", self.m.read(va, 4 * n))
        return v[0] if n == 1 else v

    def f64(self, va):
        return struct.unpack("<d", self.m.read(va, 8))[0]
