"""P0165, P0166: what the bodies of players, animals and drivers do is, after a time, the same at 30 to 400 frames a second.

Each function runs over the frames of half a second towards a goal that stays put or moves evenly, with the game's own code
and stand-ins for the engine around it.
"""
import math
import struct

from session import Session

FPS = (30, 60, 144, 400)
PACK = lambda *x: struct.pack(f"<{len(x)}f", *x)  # noqa: E731
ZERO_CALL = 0x5FF1F8  # a virtual function that answers 0
ONE_CALL = 0x5FF1F0
state = {}


def even(name, run, want=None, within=0.01, apart=0.1):
    """run(fps, original) at each rate: ours are alike, as the original at 30, whose own differ"""
    at_30 = run(30, True)
    scale = abs(at_30)
    if want is not None:
        assert abs(at_30 - want) < within * scale, f"{name}: the scene gives {at_30}, not {want}"
    for fps in FPS:
        got = run(fps, False)
        assert abs(got - at_30) < within * scale, f"{name} at {fps} fps: {got}, the original has {at_30} at 30"
    worst = max(abs(run(fps, True) - at_30) for fps in FPS)
    assert worst > apart * scale, f"{name}: the original should depend on the frame rate"


def proxy(w):
    return w.alloc(struct.pack("<QQQ", 0, 1, w.alloc(bytes(0x100))))


class Pawn:
    def __init__(self, w):
        self.w = w
        vtable = w.alloc(bytes(0x100) + struct.pack("<QQ", ZERO_CALL, ZERO_CALL) + bytes(0x100))
        self.data = w.alloc(bytes(0x1800))
        pawn = bytearray(0x200)
        struct.pack_into("<QQ", pawn, 0, vtable, proxy(w))
        struct.pack_into("<Q", pawn, 0x70, self.data)
        self.va = w.alloc(bytes(pawn))
        self.desired, self.effective = self.data + 0x400, self.data + 0x600


def component(r):
    return state.get("component", 0)


def left(share, seconds=0.5):
    return (1 - share) ** (30 * seconds)


# --- takedowns
def takedown_turn(call):  # the animation of turning, while the body turns by 90 degrees a second
    def run(fps, original):
        with Session(call) as s:
            w, p = s.w, Pawn(s.w)
            state["component"] = w.alloc(bytes(0x400))
            va = w.alloc(bytes(0x200))
            w.u64(va + 0x18, p.va)
            w.f32(va + 0xC4, math.radians(90) / fps)
            for _ in range(fps // 2):
                s.run(TAKEDOWN_MOVE, [va, ("f", 1 / fps)], original=original)
            assert abs(s.f32(p.effective + 0x94) - math.radians(45)) < 0.02
            return s.f32(va + 0xD0)
    even("a takedown's turn", run, 90 / 135 * (1 - left(0.075)))


def takedown_rotation(call):  # another player's body has 60 degrees to go
    def run(fps, original):
        with Session(call) as s:
            w, p = s.w, Pawn(s.w)
            state["component"] = 0
            va = w.alloc(bytes(0x200))
            w.u64(va + 0x18, p.va)
            w.f32(p.desired + 0x94, math.radians(60))
            for _ in range(round(fps * 0.1)):
                s.run(TAKEDOWN_TURN, [va, ("f", 1 / fps)], original=original)
                w.f32(p.effective + 0x94, s.f32(p.effective + 0x94) + s.f32(va + 0xC4))
            n = round(fps * 0.1) / fps
            return s.f32(p.effective + 0x94) / (1 - left(0.2, n))  # 144 and 400 fps have no whole number of frames
    even("another player's takedown", run, math.radians(60))
    with Session(call) as s:  # one's own turns by what its timer gives, not by this
        w, p = s.w, Pawn(s.w)
        state["component"] = w.alloc(bytes(0x400))
        va = w.alloc(bytes(0x200))
        w.u64(va + 0x18, p.va)
        w.f32(p.desired + 0x94, math.radians(60))
        w.f32(va + 0xC4, 0.125)
        state["focused"] = 1
        try:
            s.run(TAKEDOWN_TURN, [va, ("f", 0.005)])
        finally:
            state["focused"] = 0
        assert s.f32(va + 0xC4) == 0.125


# --- a player seen from outside
def third_player(call):
    def run(fps, original, seconds=0.5):
        with Session(call) as s:
            w = s.w
            va, desired, effective = (w.alloc(bytes(0x400)) for _ in range(3))
            angles = w.alloc(PACK(0, 0, 0))
            for i in range(round(fps * seconds)):
                w.f32(angles + 8, 0.5 * (i + 1) / fps)
                s.run(THIRD, [va, ("f", 1 / fps), angles, desired, effective], original=original)
            assert abs(s.f32(effective + 0x94) - 0.5 * seconds) < 1e-5, "it looks where it is to"
            return s.f32(va + 0x110)
    even("a third player's turn", run, within=0.015)  # one smoothing after another


# --- in the water
def elephant(call):
    def run(fps, original):
        with Session(call) as s:
            w = s.w
            va = w.alloc(bytes(0x1800))
            w.u32(va + 0x80, 2)
            w.u64(va + 8, proxy(w))
            w.f32(va + 0x3D4, 2.0)
            w.f32(va + 0x3E0, 5.0)
            body = w.alloc(struct.pack("<Q", w.alloc(bytes(0x270) + struct.pack("<Q", ONE_CALL))))
            state["component"] = w.alloc(bytes(0x370) + struct.pack("<Q", body) + bytes(0x40))
            for _ in range(fps // 5):
                s.run(ELEPHANT, [va, ("f", 1 / fps)], original=original)
            speed = s.f32(va + 0x3D0)
            w.u32(va + 0x80, 0)
            s.run(ELEPHANT, [va, ("f", 1 / fps)], original=original)
            assert s.f32(va + 0x3D0) == 0.0, "out of the water"
            return speed / (1 - left(0.1, fps // 5 / fps))
    even("the elephant's depth", run, 2.0 * (3.0 - 1.0))


def swim(call):
    def run(fps, original, rate=60.0, start=0.0, seconds=0.2):
        with Session(call) as s:
            w, p = s.w, Pawn(s.w)
            state["component"] = w.alloc(bytes(0x400))
            state["yaw"] = 0.0
            state["water"] = w.alloc(bytes(0x20))
            va = w.alloc(bytes(0x200))
            w.u64(va + 0x18, p.va)
            w.f32(va + 0x128, 1.0)
            w.f32(va + 0x124, start)
            n = round(fps * seconds)
            for i in range(n):
                w.f32(p.desired + 0x94, math.radians(rate) * (i + 1) / fps)
                s.run(SWIM, [va, ("f", 1 / fps)], original=original)
            speed = s.f32(va + 0x124)
            return speed / (1 - left(0.1, n / fps)) if rate else speed
    even("a swimmer's turn", run, 60.0)
    assert run(400, True, rate=9.0) == 0.0, "the original never starts a slow turn"
    assert abs(run(400, False, rate=9.0) - 9.0) < 0.1
    for fps in FPS:
        assert run(fps, False, rate=0.0, start=60.0, seconds=2.0) == 0.0, "it comes to rest"


# --- the hands of an AI driver
def driver(call):
    def run(fps, original, speed=10.0):
        with Session(call) as s:
            w = s.w
            state["component"] = w.alloc(bytes(0x400))
            state["driver"] = Pawn(w).va
            va = w.alloc(bytes(0x1A00))
            w.f32(va + 0x7C, speed)
            w.f32(va + 0x1AC, 0.5)
            w.f32(va + 0x1B8, 0.5)  # the wheels are where they are to be
            for _ in range(fps // 5):
                s.run(DRIVER, [va, ("f", 1 / fps)], original=original)
            assert s.f32(va + 0x1B8) == 0.5
            return s.f32(va + 0x1990) / (1 - left(0.1, fps // 5 / fps))
    even("a driver's hands", run, 0.5)
    assert run(144, False, speed=1.0) == 0.0, "at rest they are in the middle"


# --- straps and tails
def strap(call):
    def run(fps, original):
        with Session(call) as s:
            w, accel = s.w, 6.0  # what it hangs from speeds up evenly from rest
            va = w.alloc(PACK(-accel / fps / 2, 0, 0, 0) + bytes(0x30))
            w.write(va + 0x30, PACK(0, 0, -1, 0))
            joint = bytearray(0x40)
            struct.pack_into("<ff", joint, 0x18, 0.5, 1.0)
            struct.pack_into("<i", joint, 0x2C, -1)
            joint, zero = w.alloc(bytes(joint)), w.alloc(PACK(0, 0, -1, 0))
            n = fps // 5
            for i in range(1, n + 1):
                t = i / fps
                place = w.alloc(PACK(0, 0, 0, 1, accel * t * t / 2, 0, 0, 0))
                s.run(STRAP, [va, ("f", 1 / fps), place, joint, zero, zero, w.alloc(bytes(16))], original=original)
            return s.f32(va + 0x40) / (1 - left(0.1, n / fps))
    even("a strap", run, -3.0, within=0.02)


# --- P0166
def awake(call):
    m = call.machine
    count = m.recon.exports["?g_thirtiethsOfFrame@@3HA"]

    def run(fps, original):
        with Session(call) as s:
            w = s.w
            manager = w.alloc(struct.pack("<Q", w.alloc(bytes(0x20) + struct.pack("<Q", ZERO_CALL))))
            w.u64(w.va("?ms_instance@CEntityUpdateManager@@1PEAV1@EA"), manager)
            va = w.alloc(bytes(0x100))
            w.u32(va + 0x60, 4)
            w.write(va + 0xBA, struct.pack("<H", 30))
            passed = frames = 0
            state["asleep"] = 0
            while not state["asleep"]:
                frames += 1
                now = int(frames * 30 / fps + 1e-4)
                w.u32(count, now - passed)
                passed = now
                s.run(ENTITY, [va, ("f", 1 / fps), 0], original=original)
                assert frames < 1000
            s.run(ENTITY, [va, ("f", 1 / fps), 0], original=original)
            assert state["asleep"] == 1, "once"
            return frames / fps
    even("how long a woken entity stays awake", run, 1.0)


def asleep(r):
    state["asleep"] = state.get("asleep", 0) + 1
    return 0


def angles(r):
    r.write(r.arg(1), PACK(0, 0, state["yaw"]))
    return r.arg(1)


def turned(r):
    state["yaw"] = struct.unpack("<3f", r.read(r.arg(1), 12))[2]
    return 0


def offset(r):
    r.write(r.arg(1), bytes(12))
    return r.arg(1)


def identity(r):
    r.write(r.arg(2), PACK(0, 0, 0, 1))
    return 0


def nothing(r):
    return 0


TAKEDOWN_MOVE = "?UpdateMovement@CPawnBeautifierTakedown@@IEAAXM@Z"
TAKEDOWN_TURN = "?UpdatePlayerRotation@CPawnBeautifierTakedown@@IEAAXM@Z"
THIRD = "?SetEffectiveLookAt@CPawnBeautifierThirdPlayer@@IEAAXMAEBV?$ndAngle3@M@@AEAVCPawnDataContainer@@1@Z"
ELEPHANT = "?UpdateSwimmingDepth@CAnimalRidingComponent@@AEAAXM@Z"
SWIM = "?UpdateCamera@CPawnBeautifierSwim@@AEAAXM@Z"
DRIVER = "?UpdateEffectiveInputs@CWheeledVehicleController@@MEAAXM@Z"
STRAP = "?UpdatePointMass@CDynamicJointData@@AEAAXMAEBVCRigidTransform@@AEBVCDynamicJoint@@AEBVCVector3@@22@Z"
ENTITY = "?Update@CEntity@@UEAAXMW4EEntityUpdateFlags@@@Z"
FAKES = {
    ZERO_CALL: lambda r: asleep(r) if "asleep" in state else 0, ONE_CALL: lambda r: 1,
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": component,
    "?BelongsToGroup@CGOStateMachineDriver@@QEBA_NVCStringID@@@Z": nothing,
    "?IsDoingTakedownFromAbove@CWeaponMeleeStrategyHelper@@SA_NPEAVCPawn@@@Z": nothing,
    "?ApplySlidingSpeed@CPawn@@QEAAXAEAV?$ndVec_tpl@M$02@@@Z": nothing,
    "?UpdateMovement@CPawn@@QEAAXAEBV?$ndVec_tpl@M$02@@AEBV?$ndAngle@M@@_N2@Z": nothing,
    "?IsFocusedOn@CTerminalManager@@QEAA_NAEBV?$TEntityHandle@VCEntity@@@@@Z": lambda r: state.get("focused", 0),
    "?IsTakedownVictimHeavyUnit@CPawnBeautifierTakedown@@IEAA_NXZ": lambda r: 1,
    "?SetFloat@CAnimationComponent@@QEAAXEM@Z": nothing, "?SetAngle@CAnimationComponent@@QEAAXEM@Z": nothing,
    "?SetAngle@CAnimationComponent@@QEAAXEVCAngle@@@Z": nothing,
    "?SetCameraOffset@CPawnDataContainer@@QEAAXAEBV?$ndAngle3@M@@_N@Z": nothing,
    "?Update@STurnOnSpotHelper@BeautifierHelpers@@QEAAXMAEBV?$ndAngle@M@@@Z": nothing,
    "?GetOffsetPos@CSoundOcclusionObject@CSoundOcclusionComponent@@QEBA?AV?$ndVec_tpl@M$02@@XZ": offset,
    "?GetWaterDepthAtPos@?A0x07862d8a@@YAMAEBV?$ndVec_tpl@M$02@@@Z": lambda r: ("f", 3.0),
    "?GetGlobalWaterLevel@WaterHelpers@@YAMV?$ndVec_tpl@M$02@@_N@Z": lambda r: ("f", 1.0),
    "?IsAI@CPawn@@QEBA_NXZ": lambda r: r.arg(0) == state.get("driver"),
    "?GetBodyPartRot@CPawnBody@@QEBAXW4BodyPart@1@AEAV?$Quaternion4@M@Gear@@@Z": identity,
    "?GetWaterData@CPhysWorld@@QEAAAEBUSWaterData@@AEBV?$ndVec_tpl@M$02@@_N@Z": lambda r: state["water"],
    "?GetAngles@CEntity@@QEBA?AV?$ndAngle3@M@@XZ": angles, "?SetAngles@CEntity@@QEAAXV?$ndAngle3@M@@@Z": turned,
    "?IsFirstPerson@CPawn@@QEBA_NXZ": lambda r: 1,
    "?SetDrivingAssistSplineAngle@CVehicle@@QEAAXM@Z": nothing, "?GetSeat@CVehicle@@QEAAPEAVCVehicleSeat@@K@Z": lambda r: 0x5000,
    "?GetPawnUser@CVehicleSeat@@QEBAPEAVCPawn@@XZ": lambda r: state["driver"]}
IMPORTS = {name: (lambda f: lambda r: ("f", f(r.f32(0))))(getattr(math, name[:-1])) for name in ("cosf", "sinf", "atanf", "sqrtf")} | \
    {"powf": lambda r: ("f", r.f32(0) ** r.f32(1)), "fmodf": lambda r: ("f", math.fmod(r.f32(0), r.f32(1))),
     "atan2f": lambda r: ("f", math.atan2(r.f32(0), r.f32(1)))}
CASES = [{"name": n, "ret": "void", "fakes": FAKES, "imports": IMPORTS, "check": f}
         for n, f in ((TAKEDOWN_MOVE, takedown_turn), (TAKEDOWN_TURN, takedown_rotation), (THIRD, third_player), (ELEPHANT, elephant),
                      (SWIM, swim), (DRIVER, driver), (STRAP, strap), (ENTITY, awake))]
