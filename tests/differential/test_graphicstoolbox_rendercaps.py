"""rendercaps.cpp and the window's mode in renderconfig.cpp."""
import random
import struct

rng = random.Random(40)
CONFIG = "?ms_instance@CRenderConfig@@1PEAV1@EA"
SIZE = ["?ms_monitorResolutionX@CRenderCaps@@1IA", "?ms_monitorResolutionY@CRenderCaps@@1IA"]


def log(r, *what):
    r.m.calls.append(what)


def monitor_info(r):
    log(r, "GetMonitorInfoA", r.arg(0), struct.unpack("<I", r.read(r.arg(1), 4))[0])
    r.write(r.arg(1) + 4, struct.pack("<4i", -1920, 100, 640, 1540))
    return 1


WINDOWS = {"GetActiveWindow": lambda r: 0x4440, "GetMonitorInfoA": monitor_info,
           "MonitorFromWindow": lambda r: log(r, "MonitorFromWindow", r.arg(0), r.arg(1) & 0xFFFFFFFF) or 0x3330}


def config(fullscreen=0, borderless=0, aspect=0, args=(), ret_this=True):
    def setup(w):
        c = w.alloc(0x200)
        w.write(c + 0x20, struct.pack("<5I", 1280, 720, fullscreen, 7, borderless))
        w.u32(c + 0x44, aspect)
        w.u64(w.va(CONFIG), c)
        for name, value in zip(SIZE, (2560, 1440)):
            w.u32(w.va(name), value)
        return [c, *args] if ret_this else list(args)
    return setup


def validate(modes, width, height, aspect):
    def setup(w):
        config(aspect=aspect)(w)
        data = b"".join(struct.pack("<32xIIB3xI", *m) for m in modes)
        first = w.alloc(struct.pack("<2I", 4, 2))
        lists = struct.pack("<QIIQII", w.alloc(data), len(modes), len(modes) << 6, first, 2, 2 << 6)
        return [w.alloc(struct.pack("<Q", 0) + lists + bytes(0x38)), width, height]
    return setup


MODES = [(1280, 720, 0, 4), (1920, 1080, 0, 4), (1920, 1200, 0, 3), (800, 600, 0, 2), (2560, 1440, 1, 6)]
VALID = [validate(MODES, w, h, a) for w, h, *_ in MODES for a in (0, 2, 3, 4)]
VALID += [validate(MODES[:rng.randrange(1, 6)], rng.randrange(600, 3000), rng.randrange(400, 2000), rng.randrange(7))
          for _ in range(80)]
VALID += [validate(MODES, 640, 480, 1), validate(MODES, 0xFFFFFFFF, 0, 1)]
MODE = [config(f, b) for f in (0, 1, 2) for b in (0, 1, 5)]

CASES = [
    {"name": "?DetectDesktopMonitorResolution@CRenderCaps@@SAXXZ", "ret": "void", "inputs": [[]], "imports": WINDOWS},
    *({"name": f"?DesktopMonitorResolution{a}@CRenderCaps@@SAIXZ", "ret": "u32", "inputs": [config(ret_this=False)]}
      for a in "XY"),
    {"name": "?ValidateResolutions@CRenderCaps@@QEAAXKK@Z", "ret": "void", "inputs": VALID},
    {"name": "?GetWindowMode@CRenderConfig@@QEBA?AW4EWindowMode@1@XZ", "ret": "u32", "inputs": MODE},
    {"name": "?SetWindowMode@CRenderConfig@@QEAAXW4EWindowMode@1@@Z", "ret": "void",
     "inputs": [config(f, b, args=(m,)) for f in (0, 1) for b in (0, 1) for m in (0, 1, 2, 3)]},
    *({"name": f"?GetWindowResolution{a}@CRenderConfig@@QEBAKXZ", "ret": "u32", "inputs": MODE} for a in "XY"),
]
