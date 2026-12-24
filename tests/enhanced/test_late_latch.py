"""P0050 to P0053, the late latch. Whole frames go through the renderer's own CHighLevelViewInfo::Initialize, which makes a
view's cameras and constants, with the four replacements in place of the originals."""
import math
import random
import re
import struct
from pathlib import Path

import latch_scene as ls
import numpy as np
import test_game_camera as pawn_camera
import test_graphicsrenderer_view as faithful
from latch_scene import f32, vec
from unicorn import UC_HOOK_CODE, x86_const

NOTE = "?LateLatchNote@@YAXAEBVCSceneCamera@@AEBV?$ndVec_tpl@M$02@@AEAVCPawn@@@Z"
ROTATE = "?LateLatchRotate@@YA?AV?$ndVec_tpl@M$02@@AEBV1@0M@Z"
SYNCHRONIZE = "?Synchronize@CSceneObjectManager@@QEAAXXZ"
UPDATE = "?Update@CCameraPawnComponent@@UEAAXMW4EEntityUpdateFlags@@@Z"
TO_CONTROL = next(c["name"] for c in faithful.CASES if "InitializeControlCameraV2" in c["name"])
SET_ANGLES = "?SetAngles@CSimpleCamera@@QEAAXAEBV?$ndAngle3@M@@@Z"
INITIALIZE = ("?Initialize@CHighLevelViewInfo@@QEAA_NV?$CSceneObjectHandle@VCSceneViewport@@@@PEBVCSceneRendererConfig@@"
              "PEAVCFreeAllAllocator@@PEAVCFreeAllAllocatorLockFree@@PEAV?$CFreeAllObjectPool@VCFrameJob@@"
              "VCDefaultFrameJobCreator@@@@PEBVCAdaptiveBloomRenderer@@PEAVCGlobalShaderParameterProvider@@"
              "W4Enum@MultiSampleType@Device3D@@@Z")
SO_FAR, TAKEN = "?LatchCountsSoFar@@YA?AULatchCounts@@XZ", "?LatchCountsTaken@@YA?AULatchCounts@@XZ"
TURN = "?LatchTurnPerCount@@YA_NAEAVCPawn@@AEAULatchTurn@@@Z"  # the input, which is test_aim.py's
SETTINGS = re.findall(r"^\s*X\(\w+,\s*(\w+),", (Path(__file__).parents[2] / "enhanced/runtime/settings.h").read_text(), re.M)
LATE_LATCH = 4 * SETTINGS.index("late_latch")
CAMERA_OFFSET = 0x80
JITTER, SIZE = (f32(0.0003), f32(-0.0005)), (1920, 1080)
DEGREE = math.pi / 180


def surface(r):
    r.write(r.arg(1), struct.pack("<2i", *SIZE))
    return 1


def jitter(r):
    r.write(r.arg(0), vec(*JITTER))
    r.write(r.arg(3), struct.pack("<I", 1))
    r.write(r.m.u64(r.m.mu.reg_read(x86_const.UC_X86_REG_RSP) + 0x28), vec(*JITTER))
    return r.arg(0)


def zeroed(size):
    def fake(r):
        r.write(r.arg(0), bytes(size))
        return r.arg(0)
    return fake


FAKES = {**ls.FAKES, 0x180292A30: surface, 0x180228BF0: lambda r: 0, 0x18030D620: jitter, 0x180292800: zeroed(0x34),
         0x180247920: lambda r: 0,  # no sky, no weather
         "?ReadCopy@CSceneEnvironment@@SAPEBV1@XZ": lambda r: 0}


class Frames:
    """A game's frames on one state. `enhanced`: calls of the replaced functions go to the replacements."""

    def __init__(self, call, enhanced=True):
        class Got(Exception):
            pass

        def grab(w):
            raise Got(w)
        try:
            call(grab)
        except Got as e:
            self.w = e.args[0]
        self.m, self.enhanced = self.w.m, enhanced
        self.hooks = []

    def __enter__(self):
        w, m = self.w, self.m
        m.reset()
        ls.rng.seed(1)
        self.last_fakes, self.last_imports = m.fakes, m.imports
        self.taken, self.turn, self.players = (0, 0), (0,) * 6, False
        self.use(FAKES, faithful.CRT)
        if self.enhanced:
            for name in (TO_CONTROL, faithful.NEAR):
                ours = m.recon.exports[name]
                self.hooks.append(m.mu.hook_add(UC_HOOK_CODE, lambda mu, *_, to=ours: mu.reg_write(x86_const.UC_X86_REG_RIP, to),
                                                begin=m.vas[name][0], end=m.vas[name][0]))
            w.u32(self.ours("?g_settings@@3UEnhancedSettings@@A") + LATE_LATCH, 1)
        self.blocks = [w.alloc(bytes(0xB0)) for _ in range(2)]
        self.other_camera = w.alloc(ls.scene_camera((0, 1, 0), (0, 0, 1)))
        self.view, self.data, viewport = ls.viewport(w, self.blocks[0], compression=(100.0, 4.0))
        self.nodes = m.u64(m.u64(ls.SCENE_CAMERAS))
        ls.container(w, 0x182C19588, [0, viewport])
        self.manager = w.alloc(struct.pack("<QQQ", 0, w.alloc(bytes(8)), 0) + bytes(0x48))
        self.info = w.alloc(bytes(0x1C60))
        self.provider = [m.read(ls.provider(w), 0x700) for _ in range(2)]
        self.count, self.arrived = 0, [3_000_000_000, -5_000_000_000]
        return self

    def __exit__(self, *_):
        for h in self.hooks:
            self.m.mu.hook_del(h)
        self.m.reset()
        self.m.fakes, self.m.imports = self.last_fakes, self.last_imports

    def ours(self, name):
        return self.m.recon.exports[name]

    def use(self, fakes, imports):
        def counts(which):
            def fake(r):
                r.write(r.arg(0), struct.pack("<2q", *which()))
                return r.arg(0)
            return fake

        def turn(r):
            r.write(r.arg(1), struct.pack("<6f", *self.turn))
            return int(self.players)
        self.m.use({**fakes, self.ours(SO_FAR): counts(lambda: self.arrived), self.ours(TAKEN): counts(lambda: self.taken),
                    self.ours(TURN): turn}, None, imports)

    def input(self, taken, turn, players):
        self.taken, self.turn, self.players = tuple(taken), turn, players

    def axes(self, pitch, yaw):
        """Front and up, by the game's own SetAngles"""
        at = self.w.alloc(bytes(0x94))
        self.m.call(self.m.vas[SET_ANGLES][0], [at, vec(pitch, 0, yaw)], "void")
        return struct.unpack("<3f", self.m.read(at + 0x64, 12)), struct.unpack("<3f", self.m.read(at + 0x70, 12))

    def frame(self, front, up, late=(0, 0), axis=None, turn=(-1e-4, -1e-4, 9, 9, 9, 9), note=True, players=True, again=None,
              position=(1000.0, -500.0, 40.0), fov=1.3, near_fov=1.0, other=False):
        """One frame, with `late` counts between the simulation and the renderer: (info, private data) as bytes"""
        m, w = self.m, self.w
        camera = self.blocks[self.count % 2]
        self.count += 1
        w.write(camera, ls.scene_camera(front, up, position, fov=f32(fov), near_fov=f32(near_fov), fractions=(0.25, 0.5, 0.125)))
        if self.enhanced:
            self.input(self.arrived, turn, players)
            if note:
                axis = np.cross(front, up) if axis is None else axis
                m.call(self.ours(NOTE), [self.other_camera if other else camera, vec(*axis), 0], "void")
            m.call(self.ours(SYNCHRONIZE), [self.manager], "void")
            self.arrived = [a + b for a, b in zip(self.arrived, late)]
        w.u64(self.nodes + 8, camera)
        w.write(self.info, bytes(0x1C60))
        w.write(self.info + 0xE40, self.provider[0] + self.provider[1])
        args = [self.info, 0x5000001, w.alloc(bytes(0x200)), 0, 0, 0, 0, 0, 0]
        assert m.call(m.vas[INITIALIZE][0], args, "bool")
        if again:  # counts that come after the first picture of a frame are the next frame's
            self.arrived = [a + b for a, b in zip(self.arrived, again)]
            m.call(m.vas[faithful.UPDATE_VIEW][0], [self.info + 0x20, self.info + 0x1C4C], "void")
        return m.read(self.info, 0x1C40), m.read(self.data, 0xC90)


CAMERAS = 0x180, 0x5A0, 0x9C0  # of the 3D context: culling, rendering, previous
MAIN, NEAR = 0xE40, 0x1540


def floats(b):
    return np.frombuffer(b, "<f4").astype(float)


DISTANCE = math.hypot(1000, 500, 40)  # from the origin to the camera


def close(a, b, what, tolerance):
    """`tolerance`: of the largest value around (16 floats). A translation sums products as large as the camera's distance
    from the origin, so a few units in the last place of that are float error too."""
    a, b = floats(a).reshape(-1, 4, 4), floats(b).reshape(-1, 4, 4)
    size = np.maximum(np.abs(b).max((1, 2)), 1)
    off = np.abs(a - b).max((1, 2))
    allowed = np.maximum(size * tolerance, 3e-7 * DISTANCE)
    i = int((off / allowed).argmax())
    assert (off <= allowed).all(), f"{what}: off by {off[i]:.2g}, the largest value being {size[i]:.3g}, at +{64 * i:X}"


def matrix(info, at):  # a provider's: clip = matrix x point
    return floats(info[at:at + 64]).reshape(4, 4)


def basis(front, up):
    return np.array([np.cross(front, up), front, up]).T


rng = random.Random(77)
YAW, PITCH = f32(-0.0066 * 1.5 * DEGREE), f32(-0.0066 * 1.5 * DEGREE)  # to the right, and down
VIEWS = [((0.1, 0.3), (40, -25)), ((0.15, 0.25), (-3, 1)), ((-0.4, 2.9), (1500, 400)), ((1.2, -3.0), (0, 0)), ((1.2, -3.0), (0, -90)),
         ((-1.3, 0.0), (7000, 0)), ((0.0, 1.0), (1, 0)), *(((rng.uniform(-1.4, 1.4), rng.uniform(-3, 3)),
                                                          (rng.randrange(-900, 900), rng.randrange(-300, 300))) for _ in range(6))]


def as_if_it_had_come_in_time(call, near_fov=1.0):
    """Frames with late counts against the original's with cameras that had them in their angles from the start"""
    plain, turned, late = [], [], []
    with Frames(call, enhanced=False) as f:
        for (pitch, yaw), (x, y) in VIEWS:
            plain.append((f.axes(pitch, yaw), None))
            turned.append((f.axes(pitch + y * PITCH, yaw + x * YAW), None))
        turned = [(a, f.frame(*a, near_fov=near_fov)) for a, _ in turned]
    with Frames(call, enhanced=False) as f:
        plain = [(a, f.frame(*a, near_fov=near_fov)) for a, _ in plain]
    with Frames(call) as f:
        late = [f.frame(*a, late=counts, turn=(YAW, PITCH, 9, 9, 9, 9), near_fov=near_fov)
                for (a, _), (_, counts) in zip(plain, VIEWS)]

    for i, (got, right, straight) in enumerate(zip(late, turned, plain)):
        for at, name in zip(CAMERAS, ("culling", "rendering", "previous")):
            close(got[0][at + 0x30:at + 0x3B0], right[1][0][at + 0x30:at + 0x3B0], f"frame {i}, {name} camera", 2e-6)
        close(got[0][MAIN + 0x20:MAIN + 0x4E0], right[1][0][MAIN + 0x20:MAIN + 0x4E0], f"frame {i}, constants", 2e-6)
        close(got[0][MAIN + 0x680:MAIN + 0x6C0], right[1][0][MAIN + 0x680:MAIN + 0x6C0], f"frame {i}, culling matrix", 2e-6)
        for at, camera in zip((0x20, 0x440, 0x860), CAMERAS):
            assert got[1][at:at + 0x420] == got[0][camera:camera + 0x420], f"frame {i}: the viewport's cameras differ from the view's"
        moved = VIEWS[i][1] != (0, 0)
        assert (got[0][CAMERAS[1]:CAMERAS[2]] != straight[1][0][CAMERAS[1]:CAMERAS[2]]) == moved, f"frame {i}: no effect"
        # Weapon and hands: the constants of the view they were placed for, and so in the same place on the screen.
        assert got[0][NEAR + 0x20:NEAR + 0x670] == straight[1][0][NEAR + 0x20:NEAR + 0x670], f"frame {i}, constants of the weapon"
        for back in (0, 1) if i else (0,):
            turn = basis(*turned[i - back][0]) @ basis(*plain[i - back][0]).T
            for _ in range(5):
                q = np.array([rng.uniform(-1, 1) for _ in range(3)])
                at = NEAR + (0x210 if back else 0x1C0)
                a = matrix(got[0], at) @ [*q, 1]
                b = matrix(right[1][0], at) @ [*(turn @ q), 1]
                assert np.abs(a - b).max() < 3e-6, f"frame {i}: the weapon is elsewhere on the screen by {np.abs(a - b).max():.2g}"


def rot(axis, angle):
    c, s = math.cos(angle), math.sin(angle)
    i, j = {"x": (1, 2), "y": (2, 0), "z": (0, 1)}[axis]
    m = np.eye(3)
    m[i, i] = m[j, j] = c
    m[i, j], m[j, i] = -s, s
    return m


def under_offsets(call):
    """Sway, recoil and shakes, which turn the camera after the pawn's pitch, stay on top of it."""
    offset = rot("z", 0.02) @ rot("y", 0.15) @ rot("x", -0.05)
    with Frames(call) as f:
        for (pitch, yaw), (x, y) in VIEWS:
            was = rot("z", yaw) @ rot("x", pitch) @ offset
            want = rot("z", yaw + x * YAW) @ rot("x", pitch + y * PITCH) @ offset
            info, _ = f.frame(was[:, 1], was[:, 2], late=(x, y), axis=rot("z", yaw)[:, 0], turn=(YAW, PITCH, 9, 9, 9, 9))
            got = floats(info[CAMERAS[1] + 0x1FC:][:24]).reshape(2, 3)
            assert np.abs(got - want.T[1:]).max() < 5e-7, f"{pitch}, {yaw}: off by {np.abs(got - want.T[1:]).max():.2g}"


def nothing_new_nothing_changed(call):
    """Without late counts, or where the view isn't the mouse's, every byte is the original's."""
    axes = {}

    def play(enhanced, **how):
        out = []
        with Frames(call, enhanced) as f:
            views = [f.axes(*angles) for angles, _ in VIEWS[:6]]
            axes["all"] = views
            for i, a in enumerate(views):
                more = {} if enhanced else {k: v for k, v in how.items() if k in ("near_fov", "fov")}
                out.append(f.frame(*a, **(how if enhanced else more)))
        return out
    for how in ({}, {"near_fov": 1.3}, {"late": (50, 60), "note": False}, {"late": (50, 60), "players": False},
                {"late": (50, 60), "other": True}, {"late": (50, 60), "turn": (YAW, PITCH, 0, 0, 0, 0)}):
        assert play(True, **how) == play(False, **how), f"{how}: not the original's result"
    with Frames(call) as f:
        front, up = f.axes(0.1, 0.2)
        f.w.u32(f.ours("?g_settings@@3UEnhancedSettings@@A") + LATE_LATCH, 0)
        got = f.frame(front, up, late=(99, 99))
    with Frames(call, enhanced=False) as f:
        assert got == f.frame(front, up), "late_latch=0 should turn it off"


def limits(call):
    """The pitch and yaw stop where the simulation's would, and a frame's second picture shows the same view."""
    with Frames(call) as f:
        front, up = f.axes(0.1, 0.2)
        for counts, limit, to in (((0, -5000), (9, 9, f32(0.05), 9), (0.15, 0.2)), ((0, 5000), (9, 9, 9, f32(0.05)), (0.05, 0.2)),
                                  ((5000, 0), (9, f32(0.03), 9, 9), (0.1, 0.17)), ((-5000, 0), (f32(0.02), 9, 9, 9), (0.1, 0.22))):
            info, _ = f.frame(front, up, late=counts, turn=(YAW, PITCH, *limit))
            want = f.axes(*to)
            close(info[CAMERAS[1] + 0x1FC:][:24] + bytes(40), vec(*want[0], *want[1]) + bytes(40), f"limit {limit}", 1e-6)
        info, data = f.frame(front, up, late=(100, 0), turn=(YAW, PITCH, 9, 9, 9, 9), again=(500, 0))
        assert data[0x440:0x860] == info[CAMERAS[1]:CAMERAS[1] + 0x420] == data[0x860:0xC80], "two views in one frame"
        # What came after it is still there for the next frame, whose simulation has taken all.
        info, _ = f.frame(front, up)
        close(info[CAMERAS[1] + 0x1FC:][:24] + bytes(40), vec(*front, *up) + bytes(40), "the frame after", 1e-7)


def handed_over_once(call):
    """A frame that notes nothing after one that did, as when the game is paused, isn't turned by the old note."""
    with Frames(call) as f:
        a = f.axes(0.1, 0.2)
        f.frame(*a, late=(10, 0), turn=(YAW, PITCH, 9, 9, 9, 9))
        f.count -= 1  # the camera didn't change either
        info, _ = f.frame(*a, late=(700, 0), note=False)
        close(info[CAMERAS[1] + 0x1FC:][:24] + bytes(40), vec(*a[0], *a[1]) + bytes(40), "paused", 1e-7)


def note(call, offset=(0, 0, 0), players=True, first=True, enabled=True, look_at=False, **how):
    """What the camera component notes for the latch: (camera, pitch axis, counts taken, turn)"""
    with Frames(call) as f:
        w, m = f.w, f.m
        f.use({**pawn_camera.FAKES, "?IsFirstPerson@CPawn@@QEBA_NXZ": lambda r: int(first)}, pawn_camera.CRT)
        f.input((11, -12), (1, 2, 3, 4, 5, 6), players)
        s = pawn_camera.Scene(w, **{"active": 1, **how})
        w.write(s.data + pawn_camera.EFFECTIVE + CAMERA_OFFSET, vec(*map(f32, offset)))
        w.write(f.ours("?g_settings@@3UEnhancedSettings@@A") + LATE_LATCH, struct.pack("<i", enabled))
        if look_at:
            w.write(s.camera + 0xE0, w.vector([bytes(8)]))
        m.call(f.ours(UPDATE), [s.camera, ("f", 0.125), 0], "void")
        at = f.ours("s_noted")
        return (m.u64(at), struct.unpack("<3f", m.read(at + 8, 12)), struct.unpack("<2q", m.read(at + 24, 16)),
                struct.unpack("<6f", m.read(at + 40, 24)))


def noted(call):
    camera, _, taken, turn = note(call)
    assert camera and taken == (11, -12) and turn == (1, 2, 3, 4, 5, 6), "the note is wrong"
    x, y, z, s = 0.1, -0.2, 0.3, math.sqrt(1 - 0.14)  # the camera bone's rotation in Scene
    right = (1 - 2 * (y * y + z * z), 2 * (x * y + s * z), 2 * (x * z - s * y))
    for offset in ((0, 0, 0), (0.1, 0, 0), (0, 0.2, 0), (0, 0, -0.3), (0.05, -0.1, 0.2)):
        got = note(call, offset=offset)[1]
        assert max(abs(a - b) for a, b in zip(got, right)) < 1e-6, f"offset {offset}: pitch axis {got}, the bone's is {right}"
    for how in ({"players": False}, {"first": False}, {"enabled": False}, {"blend": 0.4}, {"look_at": True}, {"locked": 1}, {"active": 0},
                {"updated": 0}, {"ok": False}, {"focus": False}):
        assert not note(call, **how)[0], f"{how}: should leave the view alone"


def silent(fake):
    """The replacement asks for the pawn a second time, which changes nothing: these lookups aren't compared."""
    def wrapped(r):
        result = fake(r)
        r.m.calls.pop()
        return result
    return wrapped


def the_view(call):
    nothing_new_nothing_changed(call)
    limits(call)
    under_offsets(call)


def the_weapon(call):
    as_if_it_had_come_in_time(call)
    as_if_it_had_come_in_time(call, near_fov=1.3)  # the same as the world's: another way through the original


PAWN_FAKES = {**pawn_camera.FAKES, "?IsFirstPerson@CPawn@@QEBA_NXZ": lambda r: 1}
for lookup in ("?GetGenericEntity@CEntitySystem@@QEAA?AV?$TEntityHandle@VCBaseEntity@@@@AEBVCStringID@@VEntityId@@@Z",
               pawn_camera.GET_COMPONENT):
    PAWN_FAKES[lookup] = silent(PAWN_FAKES[lookup])

CASES = [
    {"name": UPDATE, "ret": "void", "check": noted, "same": next(c for c in pawn_camera.CASES if c["name"] == UPDATE)["inputs"],
     "fakes": PAWN_FAKES, "imports": pawn_camera.CRT},
    {"name": SYNCHRONIZE, "ret": "void", "check": handed_over_once, "same": faithful.CASES[-1]["inputs"], "fakes": faithful.KINDS.fakes},
    *({"name": name, "ret": "void", "check": check, "fakes": ls.FAKES, "imports": faithful.CRT,
       "same": next(c for c in faithful.CASES if c["name"] == name)["inputs"]}
      for name, check in ((TO_CONTROL, the_view), (faithful.NEAR, the_weapon))),
]
