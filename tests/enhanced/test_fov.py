"""P0080 to P0082: field of view. A frame here is the original's CCameraPawnComponent::Update, with its two functions that
P0080 replaces redirected as in the game, then the original's conversion to the renderer's camera; what is checked is the
projection matrix it ends in."""
import math
import struct

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RIP as RIP

import test_engine_camera as engine
import test_game_camera as pawn
import test_graphicstoolbox_camera as toolbox
from test_game_camera import SKILLS, Scene, f32, vec

UPDATE_FOV = "?UpdateCurrentFOV@CCameraPawnComponent@@AEAAXAEAVCPawnFOV@@00MAEAMMPEAVCPawn@@@Z"
UPDATE = "?Update@CCameraComponent@@UEAAXMW4EEntityUpdateFlags@@@Z"
PAWN_UPDATE = "?Update@CCameraPawnComponent@@UEAAXMW4EEntityUpdateFlags@@@Z"
CONVERT = ("?ConvertSceneToControlCamera@CCameraHelper@@SAXAEBVCSimpleCamera@@AEAVCControlCamera@@AEBV?$ndVec_tpl@M$01@@"
           "MPEBU?$Matrix44_tpl@M@@@Z")
ZOOM_FACTOR = "?ComputeZoomFactorV2@?A0x6521035f@@YAMAEBVCSceneCamera@@@Z"
FOV_XY = "?GetFovXY@@YAXMMAEAM0@Z"
TAG = "?UpdateTagIndicator@CTaggableComponent@@AEAAXM@Z"
WIDE, ULTRAWIDE, SUPERWIDE, SIXTEEN_TEN, FOUR_THREE = (1920, 1080), (2560, 1080), (3840, 1080), (1920, 1200), (1024, 768)
SCREENS = (WIDE, ULTRAWIDE, SUPERWIDE, SIXTEEN_TEN, FOUR_THREE)
GAME = 75
D = math.pi / 180
half = lambda degrees: math.tan(degrees * D / 2)

live = False  # whether calls of the replaced functions reach the replacements
binoculars = False


def redirect(name):
    def fake(r):
        at = r.m.vas[name][0]
        if live and r.mu.reg_read(RIP) == at:
            r.mu.reg_write(RIP, r.m.recon.exports[name])
        return NotImplemented
    return fake


IMPORTS = {**toolbox.CRT, **pawn.CRT}
FAKES = {**pawn.FAKES, **toolbox.VIDEO, UPDATE_FOV: redirect(UPDATE_FOV), UPDATE: redirect(UPDATE),
         "?AreBinocularsEquipped@CPawn@@QEBA_NXZ": lambda r: int(binoculars)}


def settings(w, fov, affected=1):
    at = w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"]
    w.write(at + 8, struct.pack("<fi", fov, affected))


class View:
    """The first-person camera over a number of frames."""

    def __init__(self, w, fov=120, affected=1, screen=WIDE, ours=True, scale=1.0, **scene):
        self.w, self.ours, self.screen = w, ours, screen
        settings(w, fov, affected)
        self.s = Scene(w, separate_near=1, active=1, gone=1, fov=GAME * D, near_fov=65 * D, **scene)
        config = w.m.u64(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"))
        w.write(config + 0x4C, struct.pack("<IIf", 1, 0, scale))
        toolbox.MODE = bytes(32)
        info = w.va("?ms_typeInfo@CSceneCamera@@2V?$CSceneObjectTypeInfo@VCSceneCamera@@@@A")
        self.picture = w.m.u64(w.m.u64(w.m.u64(info + 0x40)) + 8)
        w.u32(self.picture + 8, 0)  # a perspective
        for at in (0x18, 0x48, 0x78, 0xA8, 0xD8, 0x108):
            self.slot(at, 0, 0)

    def slot(self, at, share, degrees, enabled=None):
        """One of the pawn's CPawnFOVs. Its own update, which moves the share, is not run here."""
        self.w.u8(self.s.data + SKILLS + at + 9, share > 0 if enabled is None else enabled)
        self.s.fov(at, share, share, degrees * D)

    def aim(self, share, zoom, near=65, enabled=None):
        self.w.u8(self.s.data + SKILLS + 0x17D, share > 0 if enabled is None else enabled)
        self.slot(0x78, share, zoom, enabled)
        self.slot(0xA8, share, near, enabled)
        return self

    def frame(self, dt=0.016):
        global live
        live = self.ours
        try:
            m = self.w.m
            m.call(m.vas[PAWN_UPDATE][0], [self.s.camera, ("f", f32(dt)), 2], "void")
        finally:
            live = False
        return self

    def floats(self, va, n):
        return struct.unpack(f"<{n}f", self.w.read(va, 4 * n))

    def game(self):
        """The game's own current and near field of view, in degrees."""
        return [x / D for x in self.floats(self.s.camera + 0x14C, 2)]

    def lens(self):
        """Tangents of half the picture: horizontal, vertical, and horizontal for weapon and hands."""
        w = self.w
        c = w.alloc(bytes(0x420))
        w.write(c + 0x3C0, toolbox.IDENTITY)
        w.m.call(w.m.vas[CONVERT][0], [self.picture + 8, c, vec(*self.screen), ("f", 1.0), 0], "void")
        projection = self.floats(c + 0xF0, 16)
        return 1 / projection[0], 1 / projection[5], math.tan(self.floats(c + 0x22C, 1)[0] / 2)

    def hip(self):
        """The horizontal field of view in the setting's unit."""
        return 2 * math.atan(self.lens()[1] * 16 / 9) / D

    def zoom_factor(self):
        m = self.w.m
        return struct.unpack("<f", struct.pack("<I", m.call(m.vas[ZOOM_FACTOR][0], [self.picture], "float")))[0]


def near_to(got, wanted, what, by=2e-4):
    assert abs(got - wanted) <= by * max(1, abs(wanted)), f"{what}: {got}, not {wanted}"


def scenario(call, test):
    """Runs `test` on the emulator's memory, then one plain call of the replaced function, which run.py's `call` is for."""
    def setup(w):
        test(w)
        s = View(w).s
        return [s.camera, *pawn.zoom((0, 0, 1), (0, 0, 1), (0, 0, 1), 0.0)(s)]
    call(setup)


def mw2019(hip, zoom):
    """A zoom made for a hip of 75, as MW2019 widens it: angles of a 4:3 picture times the hip's over the game's."""
    to43 = lambda x: 2 * math.atan(half(x) * 0.75) / D
    if to43(zoom) <= 30:
        return zoom
    return 2 * math.atan(half(to43(zoom) * to43(hip) / to43(GAME)) / 0.75) / D


def hip_fire(w):
    for fov in (60, 65, 75, 80, 90, 103, 110, 120):
        for screen in SCREENS:
            x, y, _ = View(w, fov, screen=screen).frame().lens()
            near_to(y, half(fov) * 9 / 16, f"vertical at {fov}, {screen}")
            near_to(x, half(fov) * 9 / 16 * screen[0] / screen[1], f"horizontal at {fov}, {screen}")


def as_the_game(w):
    """At 75, in every state, the picture is the original's to the last bit."""
    for scene in ({}, {"noise_on": 1, "noise_time": 1.7}, {"cinema": True}):
        for share in (0, 0.3, 1):
            for zoom, near in ((75, 65), (50, 55), (30, 8.75)):
                for x2 in (0, 0.5):
                    got = []
                    for ours in (False, True):
                        v = View(w, 75, ours=ours, **scene).aim(share, zoom, near)
                        v.slot(0xD8, x2, 40)
                        v.slot(0x18, 0.5, 100)
                        v.frame()
                        # weapon and hands with noise differ on purpose
                        got.append((w.read(v.picture + 8, 0xA0 if "noise_on" not in scene else 0x14),
                                    w.read(v.s.camera + 0x14C, 4)))
                    assert got[0] == got[1], f"differs from the original at 75: {scene}, {share}, {zoom}, {x2}"


def aiming(w):
    for fov in (60, 75, 90, 120):
        for zoom in (75, 65, 51, 50, 40, 39, 32, 30, 20):
            for screen in (WIDE, ULTRAWIDE, FOUR_THREE):
                shown = View(w, fov, screen=screen).aim(1, zoom).frame().hip()
                near_to(shown, mw2019(fov, zoom), f"zoom {zoom} at {fov}, affected", 1e-3)
            near_to(View(w, fov, 0).aim(1, zoom).frame().hip(), zoom, f"zoom {zoom} at {fov}, the game's own", 1e-3)
    near_to(View(w, 120).aim(1, 32, 9).frame().lens()[2], half(9), "a scope's model at 120")


def transition(w):
    """In and out without a jump or an overshoot."""
    for affected in (0, 1):
        for zoom, near in ((75, 65), (50, 55), (30, 8.75)):
            v = View(w, 120, affected)
            shown = [v.aim(i / 40, zoom, near).frame().hip() for i in range(41)]
            out = [v.aim(i / 40, zoom, near, enabled=0).frame().hip() for i in range(40, -1, -1)]
            end = mw2019(120, zoom) if affected else zoom
            near_to(shown[0], 120, "before aiming")
            near_to(shown[-1], end, "aimed", 1e-3)
            for a, b in zip(shown, shown[1:]):
                assert b <= a + 1e-3 and a - b <= (120 - end) / 40 + 0.05, f"aiming at {zoom} goes {a} to {b}"
            assert max(abs(a - b) for a, b in zip(shown, reversed(out))) < 1e-3, "aiming out isn't aiming in backwards"


def blends(w):
    """A blend that starts from the game's current field of view (BlendToFOV, BlendAndRestoreFOV) starts from the shown."""
    for affected in (0, 1):
        for zoom in (75, 60, 50, 30):
            v = View(w, 120, affected).aim(0.5, zoom)
            before = v.frame().hip()
            v.slot(0x18, 1, 0)
            w.write(v.s.data + SKILLS + 0x18 + 0x18, w.read(v.s.camera + 0x14C, 4))  # base: the current one
            v.aim(0, 85, enabled=1)
            near_to(v.frame().hip(), before, f"a blend from half way to {zoom}", 1e-4)
            v.frame()
            near_to(v.hip(), before, "the frame after", 1e-4)
            v.slot(0x78, 0, 0)
            v.slot(0x18, 0, 0)
            near_to(v.frame().hip(), 120, "back at the hip")


def effects(w):
    """Vehicles and sprint stay wider than the hip, in order, and nothing turns the projection over."""
    last = 0
    for degrees in (75, 85, 100, 115, 120):
        v = View(w, 120)
        v.slot(0x18, 1, degrees)
        shown = v.frame().hip()
        assert last < shown <= 130.01, f"{degrees} shows {shown}"
        last = shown
    for degrees in (0, 170, 250, 1000):
        for fov in (75, 120):
            v = View(w, fov, screen=SUPERWIDE)
            v.slot(0x18, 1, degrees)
            x, y, _ = v.frame().lens()
            assert 0 < y < x < 25, f"{degrees} degrees give tangents of {x} and {y}"


def camera_gadget(w):
    """The binoculars zoom from 75 to 20 without steps."""
    global binoculars
    binoculars = True
    try:
        v = View(w, 120)
        shown = [v.aim(1, 75 - i / 4).frame().hip() for i in range(221)]
    finally:
        binoculars = False
    near_to(shown[0], 120, "binoculars at rest", 1e-3)
    near_to(shown[-1], 20, "binoculars at full zoom", 1e-3)
    for a, b in zip(shown, shown[1:]):
        assert 0 < a - b < 1.2, f"binoculars go from {a} to {b}"


def hands(w):
    near_to(View(w, 75).frame().lens()[2], half(65), "hands at 75")
    for near in (65, 75, 90):
        v = View(w, 120)
        w.write(v.s.data + SKILLS + 0x138, struct.pack("<If", 1, f32(near * D)))
        got = 2 * math.atan(v.frame().lens()[2]) / D
        assert near <= got <= 90.01, f"hands made for {near} show {got}"
    got = 2 * math.atan(View(w, 120).frame().lens()[2]) / D
    near_to(got, 2 * math.atan(half(65) * math.sqrt(half(120) / half(75))) / D, "hands at 120", 1e-3)


def noise(w):
    """B0030: one step a frame, and the same for weapon and world."""
    for ours in (False, True):
        v = View(w, 75, ours=ours, noise_on=1, noise_target=0.1).frame(0.1)
        near_to(v.floats(v.s.camera + 0x164, 1)[0], 0.015 if ours else 0.03, "noise after a frame", 1e-6)
        if ours:
            now = v.game()
            near_to((now[0] - 75) * D, (now[1] - 65) * D, "noise of weapon and world", 1e-6)
            near_to((now[0] - 75) * D, 0.015, "noise of the world", 1e-6)


def detail(w):
    """The level of detail goes by the zoom factor: a wide view is no zoom out, and aiming still is a zoom in."""
    for fov in (60, 75, 90, 120):
        assert View(w, fov).frame().zoom_factor() <= 1.000001, f"less detail at {fov}"
        own = View(w, 75, ours=False).aim(1, 30).frame().zoom_factor()
        assert View(w, fov).aim(1, 30).frame().zoom_factor() <= own + 1e-6, f"less detail in a scope at {fov}"
    v = View(w, 120, ours=False, scale=1.6)
    assert v.frame().zoom_factor() > 1.1, "the original should lose detail with its scale"


def debug_and_scale(w):
    near_to(View(w, 120, debug_fov=50 * D).frame().hip(), 50, "the debug field of view")
    near_to(View(w, 120, scale=1.3).frame().hip(), 120, "with a scale in the game's configuration")


def pawn_view(call):
    for test in (hip_fire, as_the_game, aiming, transition, blends, effects, camera_gadget, hands, noise, detail,
                 debug_and_scale):
        scenario(call, test)


# --- the other cameras
def other(w, vtable, fov=120, scale=1.2, on=lambda i: 0, ours=True, frames=1, reset=True):
    """Frames of a camera of its own: (fov, near, typical) after each, in degrees. `on`: whether its override is."""
    settings(w, fov)
    c, *_ = engine.update(0, 0.0, 0.016, 0, f32(scale))(w)
    w.u64(c, w.va(f"??_7{vtable}@@6B@"))
    info = w.va("?ms_typeInfo@CSceneCamera@@2V?$CSceneObjectTypeInfo@VCSceneCamera@@@@A")
    picture = w.m.u64(w.m.u64(w.m.u64(info + 0x40)) + 8)
    out = []
    for i in range(frames):
        w.u8(c + 0x74, on(i))
        if reset or not i:
            for at in (0x14, 0x1C, 0x24):
                w.write(picture + at, vec(*[f32(GAME * D)] * 2))
        w.m.call(w.m.recon.exports[UPDATE] if ours else w.m.vas[UPDATE][0], [c, ("f", f32(0.016)), 2], "void")
        out.append([x / D for x in struct.unpack("<6f", w.read(picture + 0x14, 24))[::2]])
    return out


def others(w):
    fixed, vehicle = "CCameraComponent", "CCameraThirdVehicleComponent"
    near_to(other(w, vehicle)[0][0], 120, "behind a vehicle")
    near_to(other(w, vehicle)[0][2], 120, "behind a vehicle, typical")
    near_to(other(w, fixed)[0][0], 75, "a camera of its own")
    # in place, each frame: the original multiplies again and again (B0032)
    near_to(other(w, fixed, frames=20, reset=False)[-1][0], 75, "a camera that sets its field of view once")
    assert other(w, fixed, frames=4, reset=False, ours=False)[-1][0] > 150, "the original should scale each frame"
    # an override (cinematics) is shown as authored, reached linearly, and leaves nothing behind
    authored = f32(0.7) / D
    for name, base in ((fixed, 75), (vehicle, 120)):
        steps = other(w, name, on=lambda i: 1, frames=25, reset=name == vehicle)
        near_to(steps[-1][0], authored, f"an override of {name}")
        near_to(steps[4][0], base + (authored - base) * (5 * 0.016 / 0.3), f"an override of {name} on the way", 1e-3)
    near_to(other(w, vehicle, on=lambda i: 1, frames=25)[-1][2], 75, "typical during an override")
    near_to(other(w, fixed, on=lambda i: i < 5, frames=30, reset=False)[-1][0], 75, "after an override")
    assert abs(other(w, fixed, on=lambda i: i < 5, frames=30, reset=False, scale=1.0, ours=False)[-1][0] - 75) > 1, \
        "the original should keep some of an override"


def camera_update(call):
    def setup(w):
        others(w)
        return engine.update(0, 0.0, 0.016, 0, 1.0)(w)
    call(setup)


# --- the shadows' reach
def shadows(call):
    out = {}

    def one(fov, aspect):
        def setup(w):
            toolbox.config(w, 0, 1, 0)
            out["x"], out["y"], out["w"] = w.alloc(bytes(4)), w.alloc(bytes(4)), w
            return [("f", f32(fov * D)), ("f", f32(aspect)), out["x"], out["y"]]
        return setup

    seen = {}

    def through(original, *what):
        # the result is read before the memory is put back: by a second call that starts with the first
        def setup(w):
            args = one(*what)(w)
            m = w.m
            m.call(m.vas[FOV_XY][0] if original else m.recon.exports[FOV_XY], args, "void")
            seen["got"] = [struct.unpack("<f", w.read(a, 4))[0] for a in args[2:]]
            return args
        call(setup)
        return [math.tan(v / 2) for v in seen["got"]]

    for fov in (75, 120):
        for width, height in SCREENS:
            x, y = through(False, fov, width / height)
            near_to(y, half(fov) * 9 / 16, f"shadows' height at {fov}, {width}x{height}")
            near_to(x, half(fov) * 9 / 16 * width / height, f"shadows' width at {fov}, {width}x{height}")
    assert through(True, 75, 64 / 27)[0] < half(75) * 1.01, "the original should ignore wide pictures"


# --- the signs above tagged targets
def signs(call):
    """With a stand-in for the original, which gets the scales the sign is drawn with."""
    def one(shown, used, wanted):
        def setup(w):
            m = w.m
            view = m.recon.exports["?g_playerView@@3USPlayerView@@A"]
            w.write(view, struct.pack("<QI4f", 0x1000, used, *(f32(x * D) for x in (75, 65, shown, 65))))
            tagged = w.alloc(bytes(0x54) + vec(2, 3) + bytes(0x200))
            scales = lambda: struct.unpack("<2f", w.read(tagged + 0x54, 8))
            given = []
            original = m.u64(m.recon.exports["__imp_original$" + TAG])
            m.fakes[original] = ("the original", lambda r: given.append((r.arg(0) == tagged, scales(), r.f32(1))))
            if original not in m.hooks:
                m.hooks[original] = m.mu.hook_add(UC_HOOK_CODE, m._fake, begin=original, end=original)
            m.call(m.recon.exports[TAG], [tagged, ("f", 0.5)], "void")
            assert len(given) == 1 and given[0][0] and given[0][2] == 0.5, f"the original got {given}"
            near_to(given[0][1][0], 2 * wanted, f"width at {shown}")
            near_to(given[0][1][1], 3 * wanted, f"height at {shown}")
            assert scales() == (2, 3), "the scales aren't put back"
            return [tagged, ("f", 0.5)]
        return setup
    for case in ((120, True, half(120) / half(75)), (50, True, half(50) / half(75)), (75, True, 1), (120, False, 1)):
        call(one(*case))


CASES = [
    {"name": UPDATE_FOV, "ret": "void", "check": pawn_view, "fakes": FAKES, "imports": IMPORTS},
    {"name": UPDATE, "ret": "void", "check": camera_update, "fakes": {**engine.FAKES}, "imports": {**IMPORTS, **engine.CRT}},
    {"name": FOV_XY, "ret": "void", "check": shadows, "fakes": toolbox.VIDEO, "imports": toolbox.CRT},
    {"name": TAG, "ret": "void", "check": signs},
]
