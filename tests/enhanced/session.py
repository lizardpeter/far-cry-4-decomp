"""For checks that run a function many times on one state, which `call` puts back after each call."""
import struct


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
        """Sets one of g_settings, by its place in settings.h"""
        import re
        from pathlib import Path
        text = (Path(__file__).parents[2] / "enhanced/runtime/settings.h").read_text()
        fields = re.findall(r"^\s*X\((\w+),\s*(\w+),", text, re.M)
        i = [n for _, n in fields].index(name)
        self.w.write(self.ours("?g_settings@@3UEnhancedSettings@@A") + 4 * i,
                     struct.pack("<f" if fields[i][0] == "float" else "<i", value))

    def f32(self, va, n=1):
        v = struct.unpack(f"<{n}f", self.m.read(va, 4 * n))
        return v[0] if n == 1 else v

    def f64(self, va):
        return struct.unpack("<d", self.m.read(va, 8))[0]
