"""P0115, P0116: how far a mouse count turns the views that aren't the pawn's own"""
import math
import random
import struct

import test_aim as aim
import test_game_look as look
from harness import World
from session import Session

CONTEXT = aim.CONTEXT
SPECTATOR = f"?Execute@CSpectatorInputListener@@UEAAXAEBVCActionValue@@{CONTEXT}@Z"
VEHICLE = f"?Execute@CVehicleInputListener@@UEAAXAEBVCActionValue@@{CONTEXT}@Z"
RIDER = "?ComputeCamLookAngles@CPawnBeautifierRidableEntity@@IEAAXMPEAVCPhysComponent@@AEAV?$ndAngle3@M@@@Z"
OFFSET = "?UpdateCameraOffset@CPawnInputListener@@AEAAXM@Z"
KILLCAM, SPECTATE, MOUSE_LOOK = 0x0FF29F13, 0x0AFDEBEA, 0x957D316C
DEGREE = math.pi / 180


def action(signal, x, y, mouse=1):
    """As CInputController sends it: the value is the counts times the map's sensitivity"""
    return struct.pack("<I6fI2iB3x", signal, x * 0.0002, y * 0.0002, 0, x, y, 0, 2, -1, -1, mouse)


def world(w, dt=0.01, paused=0, invert=0, pad_invert=0):
    """The clock, the profile and the settings; returns the clock"""
    timer = bytearray(0xB0)
    struct.pack_into("<d", timer, 0x48, dt)
    timer[0x58] = paused
    timer = w.alloc(bytes(timer))
    w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), timer)
    config = bytearray(0x200)
    struct.pack_into("<If", config, 0x88, invert, 0)
    struct.pack_into("<f", config, 0x90, 0.85)
    struct.pack_into("<2I", config, 0x94, pad_invert, pad_invert)
    profile = w.alloc(bytes(0xB8) + struct.pack("<Q", w.alloc(bytes(config))) + bytes(64))
    w.u64(w.va("?ms_instance@CGamerProfileManager@@1PEAV1@EA"), w.alloc(bytes(0x40) + struct.pack("<Q", profile) + bytes(64)))
    w.write(w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], struct.pack("<2f", 1.5, 1.0))
    return timer


def spectator(act, **options):
    def setup(w):
        world(w, **options)
        camera = w.alloc(bytes(0xE0) + struct.pack("<4f", 0.25, -0.5, 3.0, 4.0) + bytes(32))
        return [w.alloc(bytes(0x18) + struct.pack("<Q", camera)), act, 0]
    return setup


def spectator_turns(call):
    m, rng = call.machine, random.Random(3)
    for signal in (SPECTATE, KILLCAM):
        for invert in (0, 1):
            m.reset()
            w = World(m)
            timer = world(w, invert=invert)
            camera = w.alloc(bytes(0x120))
            me, act = w.alloc(bytes(0x18) + struct.pack("<Q", camera)), w.alloc(bytes(0x30))
            total = [0, 0]
            for i in range(2000):
                x, y = rng.randrange(-3, 8), rng.randrange(-2, 3)
                paused = i % 50 == 49
                if not paused:
                    total = [total[0] + x, total[1] + y]
                w.write(timer + 0x48, struct.pack("<d", rng.choice((0.0, 0.0004, 0.01, 0.05))))
                w.write(timer + 0x58, bytes([paused]))
                w.write(act, action(signal, x, y))
                m.call(m.recon.exports[SPECTATOR], [me, act, 0], "void")
                assert m.read(camera + 0xE8, 8) == bytes(8), "the update would turn it once more"
            got = struct.unpack("<2f", m.read(camera + 0xE0, 8))
            unit = 1.5 * aim.UNIT * DEGREE
            for g, n in zip(got, (-total[0], -total[1] if invert else total[1])):
                assert abs(g - n * unit) < 1e-6, f"{n} counts turn by {g / DEGREE} degrees, not {n * unit / DEGREE}"
    m.reset()


def script_look(call):
    """While a script holds the pawn: the offset of the camera"""
    m = call.machine
    rng = random.Random(6)
    ends = []
    for enhanced in (True, False):
        for dts in ((0.001,), (0.0166,), (0.0004, 0.05, 0.007)):
            g = aim.Game(m, enhanced=enhanced, busy=1)
            desired = g.data + 0x400
            effective = g.data + 0x600
            g.w.u64(desired, g.pawn)
            total = [0, 0]
            for _ in range(200):
                x, y = rng.randrange(0, 9), rng.randrange(-2, 3)
                total = [total[0] + x, total[1] + y]
                g.frame(x, y, rng.choice(dts))
                m.write(effective + 0x80, m.read(desired + 0x80, 12))  # as the pawn's update does
            got = struct.unpack("<3f", m.read(desired + 0x80, 12))
            if enhanced:
                for a, n in zip((got[2], got[0]), (-total[0], total[1])):
                    assert abs(abs(a) - abs(n) * 1.5 * aim.UNIT * DEGREE) < 1e-5, f"{n} counts at {dts} s turn by {a / DEGREE} degrees"
                assert got[2] < 0
            else:
                ends.append(got[2] / total[0])
    assert abs(ends[1]) > 5 * abs(ends[0]), f"the original should depend on the frame time: {ends}"
    aim.done(m)


# --- a vehicle
BEAUTIFIER = [0]
RIDER_FAKES = {
    0x5FF300: lambda r: (r.write(r.arg(1), struct.pack("<Q", BEAUTIFIER[1])), r.arg(1))[1],
    "?GetClassHierarchyInfo@CPawn@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": lambda r: 0x7000,
    "?GetClassHierarchyInfo@CPawnBeautifierComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": lambda r: 0x7000,
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": lambda r: 0x7100,
    "?GetCurrentVehicle@CVehicle@@SAPEAV1@PEBVCPawn@@@Z": lambda r: 0,
    "??$GetContextBeautifier@VCPawnBeautifierVehicle@@@CPawnBeautifierComponent@@QEAAPEAVCPawnBeautifierVehicle@@XZ": lambda r: BEAUTIFIER[0],
    "?IsGamePadActive@CProfileSpecificGameConfig@@QEBA_NXZ": lambda r: 0,
    "?GetInventoryView@CPawn@@QEAAPEAVCInventoryViewPawn@@XZ": lambda r: 0x7400,
    "?GetEquippedGadget@CInventoryViewPawn@@QEBAPEAVCGadget@@XZ": lambda r: 0,
    "?GetEquippedWeapon@CInventoryViewPawn@@QEBAPEAVCWeapon@@XZ": lambda r: 0}


def drive(w, invert=0, paused=0, dt=0.01):
    """(listener, context, clock): the pawn 0x7200 at the wheel"""
    timer = world(w, dt=dt, paused=paused, invert=invert)
    proxy = w.alloc(struct.pack("<QQQ", 5, 100, 0x7300))
    seat = bytearray(0x120)
    struct.pack_into("<I", seat, 0x14, 1)
    struct.pack_into("<Q", seat, 0x40, proxy)
    impl = w.alloc(bytes(0x18) + struct.pack("<QI", w.alloc(bytes(seat)), 1) + bytes(0x200))
    vehicle = w.alloc(bytes(0x28) + struct.pack("<QI", impl, 0) + bytes(64))
    pawn = w.alloc(bytes(0x100))
    BEAUTIFIER[:] = [w.alloc(bytes(0x18) + struct.pack("<Q", pawn) + bytes(0x12C - 0x20) + struct.pack("<3f", 0, 0, 1.5) + bytes(0x100)), proxy]
    terminal = w.alloc(struct.pack("<Q", w.alloc(struct.pack("<4Q", 0, 0, 0, 0x5FF300))))
    return w.alloc(bytes(0x18) + struct.pack("<Q", vehicle) + bytes(64)), w.alloc(struct.pack("<QB7x", terminal, 1)), timer


def vehicle_turns(call):
    m, rng = call.machine, random.Random(8)
    for enhanced in (True, False):
        ends = []
        for invert, dts in ((0, (0.001,)), (0, (0.0166,)), (1, (0.0004, 0.05))):
            m.reset()
            w = World(m)
            me, context, _ = drive(w, invert)
            angles, act = w.alloc(bytes(12)), w.alloc(bytes(0x30))
            find = m.recon.exports if enhanced else {n: m.vas[n][0] for n in (VEHICLE, RIDER)}
            total = [0, 0]
            for _ in range(300):
                x, y = rng.randrange(0, 9), rng.randrange(-2, 3)
                total = [total[0] + x, total[1] + y]
                w.write(act, action(MOUSE_LOOK, x, y))
                m.call(find[VEHICLE], [me, act, context], "void")
                m.call(find[RIDER], [BEAUTIFIER[0], ("f", rng.choice(dts)), 0, angles], "void")
            got = struct.unpack("<3f", m.read(angles, 12))
            ends.append(got[2] / total[0])
            if enhanced:
                unit = 1.5 * aim.UNIT * DEGREE
                for g, n in ((got[2], -total[0]), (got[0], -total[1] if invert else total[1])):
                    assert abs(g - n * unit) < 2e-5, f"{n} counts at {dts} s turn by {g / DEGREE} degrees, not {n * unit / DEGREE}"
                m.call(find[RIDER], [BEAUTIFIER[0], ("f", 0.01), 0, angles], "void")
                assert struct.unpack("<3f", m.read(angles, 12)) == got, "the last movement turns the view again"
        if not enhanced:
            assert abs(ends[1]) > 10 * abs(ends[0]) > 0, f"the original should depend on the frame time: {ends}"
    m.reset()


def at_the_wheel(act):
    def setup(w):
        me, context, _ = drive(w)
        return [me, act, context]
    return setup


def rider(x, y, dt):
    def setup(w):
        drive(w)
        w.write(BEAUTIFIER[0] + 0x12C, struct.pack("<2f", x, y))
        return [BEAUTIFIER[0], ("f", dt), 0, w.alloc(struct.pack("<3f", 0.1, 0.2, 0.3))]
    return setup


PADS = [action(s, x, y, 0) for s in (SPECTATE, KILLCAM) for x, y in ((0, 0), (5, -3))]
def old_value(call):
    """A stick's value from an earlier frame, while the look is locked or no action comes"""
    with Session(call) as s:
        for original in (False, True):
            for received in (0, 1):
                s.m.reset()
                me = look.scene(s.w, look=(0.5, 0.25), mouse=0, angles=(0.0, 0.0, 0.0), last=(1e18, 1e18))
                s.w.write(me + 0xE6, bytes([received]))
                s.run(aim.UPDATE, [me, ("f", 0.01)], original=original)
                turned = s.f32(s.m.u64(s.m.u64(me + 0x188) + 0x70) + 0x400 + 0x8C, 3)
                assert (turned != (0.0, 0.0, 0.0)) == bool(received or original), f"received {received}: {turned}"


CASES = [
    {"name": aim.UPDATE, "ret": "void", "fakes": look.FAKES, "imports": look.IMPORTS, "check": old_value},
    {"name": SPECTATOR, "ret": "void", "check": spectator_turns,
     "same": [spectator(a, pad_invert=i) for a in PADS + [action(0x2B3AD402, 1, 1)] for i in (0, 1)]},
    {"name": OFFSET, "ret": "void", "fakes": {k: v for k, v in aim.FAKES.items() if k != OFFSET}, "imports": aim.IMPORTS, "check": script_look},
    {"name": VEHICLE, "ret": "void", "fakes": RIDER_FAKES, "check": vehicle_turns,
     "same": [at_the_wheel(action(MOUSE_LOOK, 3, 4, mouse)) for mouse in (0, 1)]},
    {"name": RIDER, "ret": "void", "fakes": RIDER_FAKES, "check": vehicle_turns, "same": [rider(*a) for a in ((0, 0, 0.01), (0.5, -0.25, 0.02))]}]
