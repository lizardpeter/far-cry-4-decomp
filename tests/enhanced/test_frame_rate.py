"""P0033 to P0037: one second at 30 to 1000 frames a second gives one result."""
import math
import struct

import test_engineservices_timer as timers
import test_frame_smoothing as faithful
import test_game_camera as camera
import test_game_look as look
from session import Session

FPS = (30, 60, 144, 480, 1000)
F = faithful.F
PACK = lambda *x: struct.pack(f"<{len(x)}f", *x)  # noqa: E731


def spread(results):
    return max(results) - min(results)


def alike(name, results, exact, within, originals, apart):
    """`results` are ours at each rate, all `within` of `exact`; the original's own differ by at least `apart`."""
    for fps, r in zip(FPS, results):
        assert abs(r - exact) <= within, f"{name} at {fps} fps: {r}, not {exact}"
    assert spread(originals) >= apart, f"{name}: the original should depend on the frame rate: {originals}"


# --- P0033: by a time constant
def damp(name, smooth_value=False):
    def check(call):
        def after(fps, original, seconds=0.2, factor=0.1):
            with Session(call) as s:
                out, now, target = s.w.alloc(16), s.w.alloc(PACK(0, 5, -1)), s.w.alloc(PACK(1, 5, 3))
                for _ in range(round(fps * seconds)):
                    if smooth_value:
                        s.run(name, [now, target, ("f", F(factor)), ("f", F(1 / fps)), 0], original=original)
                    else:
                        s.run(name, [out, now, target, ("f", F(factor)), ("f", F(1 / fps))], "ptr", original)
                        s.w.write(now, s.m.read(out, 12))
                x, y, z = s.f32(now, 3)
                assert abs(y - 5) < 1e-5 and abs(z - (-1 + 4 * x)) < 1e-4
                return x
        n = [round(fps * 0.2) / fps for fps in FPS]
        for fps, t in zip(FPS, n):
            assert abs(after(fps, False) - (1 - math.exp(-t / 0.1))) < 2e-5
        assert spread([after(fps, True) for fps in FPS]) > 0.03, "the original should depend on the frame rate"
        assert after(30, False, 0.1, 0.0) == 1.0, "no time constant: at once"
    return check


def camera_offset(call):
    def after(fps, original):
        with Session(call) as s:
            got = []

            def args(scene):
                got.append(scene)
                return camera.modifiers(1, (0, 0, 0), (0.5, 0.25, -0.5), 1 / fps)(scene)
            arguments = camera.scene(args)(s.w)
            for _ in range(fps // 2):
                s.run(OFFSET, arguments, original=original)
            both = [s.f32(got[0].data + camera.DESIRED + 0xEC, 3), s.f32(got[0].data + camera.EFFECTIVE + 0xEC, 3)]
            assert both[0] == both[1] and abs(both[0][0] + both[0][2]) < 1e-6
            return both[0][0]
    alike("the camera's offset after half a second", [after(f, False) for f in FPS], 0.5 * (1 - math.exp(-0.5 / 0.3)), 2e-5,
          [after(f, True) for f in FPS], 0.004)
    with Session(call) as s:  # it ends on the target and stops
        got = []
        arguments = camera.scene(lambda x: got.append(x) or camera.modifiers(1, (0, 0, 0), (0.5, 0, 0), 0.1)(x))(s.w)
        for _ in range(100):
            s.run(OFFSET, arguments)
        assert s.f32(got[0].data + camera.DESIRED + 0xEC) == 0.5
        calm = s.m.read(got[0].data, 0x800)
        s.run(OFFSET, arguments)
        assert s.m.read(got[0].data, 0x800) == calm


# --- P0034: by a share each frame
def angular_speed(call):
    def after(fps, original, rate=60.0, start=0.0, seconds=0.2):
        with Session(call) as s:
            speed, a, b = s.w.alloc(PACK(start)), s.w.alloc(PACK(0)), s.w.alloc(PACK(math.radians(rate) / fps))
            for _ in range(round(seconds * fps)):
                s.run(SPEED, [0, speed, a, b, ("f", F(1 / fps))], original=original)
            return s.f32(speed)
    n = [round(0.2 * f) / f for f in FPS]
    for fps, t in zip(FPS, n):
        assert abs(after(fps, False) - 60 * (1 - 0.9 ** (30 * t))) < 0.02, f"{fps} fps: {after(fps, False)}"
    assert abs(after(30, True) - after(30, False)) < 0.01, "at 30 fps it is the original's"
    assert spread([after(f, True) for f in FPS]) > 25, "the original should depend on the frame rate"
    assert after(1000, False, rate=5.0) > 1.0, "a slow turn should not stay at 0"
    assert after(1000, False, rate=0.0, start=60.0, seconds=3.0) == 0.0, "it should come to rest"
    assert after(144, False, rate=20000.0, seconds=3.0) < 180.01, "the limit"
    with Session(call) as s:
        speed = s.w.alloc(PACK(7.0))
        s.run(SPEED, [0, speed, s.w.alloc(PACK(0)), s.w.alloc(PACK(1)), ("f", 0.0)])
        assert s.f32(speed) == 7.0, "a paused game"


def despawning(call):
    def after(fps, original, seconds=1.0):
        with Session(call) as s:
            va, = faithful.spawns([0], 1)(s.w)
            timers.timer(s.w, ft=1 / fps)
            for _ in range(round(fps * seconds)):
                s.run(DESPAWN, [va], original=original)
            shrunk = {s.f32(va + 0x28 + 0x30 * b + 0x28) for b in range(0, 19, 4)}
            assert len(shrunk) == 1 and s.f32(va + 0x28 + 0x30 + 0x28) == 1.0
            faithful.state["over"] = 0
            result = shrunk.pop()
            s.run(DESPAWN, [va])
            assert s.f32(va + 0x28 + 0x28) == 1.0, "with room again it should be 1"
            return result
    alike("the despawning factor after a second", [after(f, False) for f in FPS], 0.96 ** 30, 1e-4,
          [after(f, True) for f in FPS], 0.29)


def ragdoll(call):
    def after(fps, original):
        with Session(call) as s:
            handle = s.w.alloc(struct.pack("<QQQ", 0, 5, s.w.alloc(0x80)))
            va = s.w.alloc(0x400)
            s.w.u64(va + 8, handle)
            s.w.u64(va + 0x20, s.w.alloc(struct.pack("<24xQ", s.w.alloc(0x80))))
            s.w.u64(0x182CEB610, s.w.alloc(bytes(8) + b"\1" + bytes(7)))
            state["body"] = s.w.alloc(0x600)
            for i in range(round(fps * 0.2)):
                state["moved"] = PACK(6 / fps, 0, -3 / fps)
                s.run(RAGDOLL, [va, ("f", F(1 / fps))], original=original)
            x, y, z = s.f32(va + 0x328, 3)
            assert y == 0 and abs(z + x / 2) < 1e-4
            return x
    n = [round(0.2 * f) / f for f in FPS]
    for fps, t in zip(FPS, n):
        assert abs(after(fps, False) - 6 * (1 - 0.8 ** (30 * t))) < 2e-3, f"{fps} fps: {after(fps, False)}"
    assert abs(after(30, True) - after(30, False)) < 1e-3
    assert spread([after(f, True) for f in FPS]) > 1.4, "the original should depend on the frame rate"


def obstruction(call):
    def calls(fps, original):
        with Session(call) as s:
            va, n = faithful.emitters(s.w, 40), 0
            for _ in range(fps):
                s.run(OBSTRUCTION, [va, ("f", F(1 / fps))], original=original)
                got = [c for c in s.m.calls if c[0].startswith("Emitter")]
                assert all(c[2] == PACK(F(1 / 60)) for c in got) or original
                n += len(got)
            return n
    alike("emitters updated in a second", [calls(f, False) for f in FPS], 300, 5, [calls(f, True) for f in FPS[:4]], 2000)
    with Session(call) as s:  # after a stall, no more than a tenth of a second is caught up
        va = faithful.emitters(s.w, 40)
        s.run(OBSTRUCTION, [va, ("f", 5.0)])
        assert 25 <= len([c for c in s.m.calls if c[0].startswith("Emitter")]) <= 30


# --- P0010, the stick
def stick(call):
    # The stick goes out over 0.1 s, stays, and comes back over 0.1 s: a turn of 0.4 half turns.
    def turned(fps, original, mouse=0):
        with Session(call) as s:
            va = look.scene(s.w, mouse=mouse, angles=(0.0, 0.0, 0.0))
            s.w.write(va + 0xE6, b"\1")  # the stick is moved in this frame
            pawn = s.m.u64(va + 0x188)
            data = s.m.u64(pawn + 0x70)
            for i in range(1, round(0.5 * fps) + 1):
                t = i / fps
                value = max(0.0, min(1.0, t / 0.1, (0.5 - t) / 0.1))
                s.w.write(va + 0x104, PACK(0.0, value))
                s.run(LOOK, [va, ("f", F(1 / fps))], original=original)
                s.w.write(data + 0x600 + 0x8C, s.m.read(data + 0x400 + 0x8C, 12))  # wanted becomes effective
            return -s.f32(data + 0x600 + 0x94) / math.pi
    alike("the turn", [turned(f, False) for f in FPS], 0.4, 2e-4, [turned(f, True) for f in FPS], 0.015)
    # One frame outwards: the whole value counts, not half of it.
    for original, expect in ((False, 0.01), (True, 0.005)):
        with Session(call) as s:
            va = look.scene(s.w, look=(0.0, 1.0), mouse=0, angles=(0.0, 0.0, 0.0))
            s.w.write(va + 0xE6, b"\1")
            s.run(LOOK, [va, ("f", F(0.01))], original=original)
            yaw = s.f32(s.m.u64(s.m.u64(va + 0x188) + 0x70) + 0x400 + 0x94)
            assert abs(-yaw / math.pi - expect) < 1e-5


# --- P0036, P0037
def first_target(call):
    for fps in FPS:
        for original in (False, True):
            call(faithful.targeting(last=-1.0, period=0.5, ft=1 / fps), original)
            got = [c for c in call.observed if c[0].startswith("Targeting")]
            assert len(got) == 1, "the first update should not wait"
            time = struct.unpack("<f", got[0][2])[0]
            assert abs(time - (fps if original else 1 / fps)) < 0.01 * time, f"{fps} fps: {time}"


def expire(call):
    import random
    rng = random.Random(1)
    lasting = 0
    for i in range(400):
        life, now = rng.uniform(0, 60), rng.choice((0.0, 16.0, 5000.0, 90000.0)) + rng.uniform(0, 100)
        for original in (False, True):
            with Session(call) as s:
                va, = timers.life(life, now, now)(s.w)
                s.run(EXPIRE, [va], original=original)
                done = s.run("?HasExpired@CLifeTimer@@QEBA_NXZ", [va], "bool", original=True)
                assert done or original, f"{life} s at {now} s has not expired"
                lasting += not done
    assert lasting > 40, "the original should fail often"


state = {}
OFFSET = next(c["name"] for c in camera.CASES if "UpdateCameraOffsetModifiers" in c["name"])
LOOK = "?UpdateLook@CPawnInputListener@@AEAAXM@Z"
SPEED = "?ComputeAngularSpeed@CPawnBeautifier@@IEAAXAEAMV?$ndAngle@M@@1M@Z"
DESPAWN = "?UpdateAggressiveDespawning@CSpawnManager@@AEAAXXZ"
RAGDOLL = "?UpdateRagdollDriver@CAnimationComponent@@AEAAXM@Z"
OBSTRUCTION = "?UpdateObstruction@CSoundEmitterManager@@QEAAXM@Z"
TARGETS = "?Update@CTargetingSystem@@QEAAXXZ"
EXPIRE = "?Expire@CLifeTimer@@QEAAXXZ"


def displacement(r):
    r.write(r.arg(1), state["moved"])
    return r.arg(1)


RAGDOLL_FAKES = {"?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": lambda r: state["body"],
                 "?SetDriver@CCharacterPhysComponent@@QEAAXW4ECharacterPhysDriver@@@Z": lambda r: 0,
                 "?GetDisplacementTranslation@CAnimModel@@QEBA?AV?$ndVec_tpl@M$02@@XZ": displacement}


def like(name, **more):
    """The faithful test's fakes and imports for a function"""
    case = next(c for m in (faithful, camera, look, timers) for c in m.CASES if c["name"] == name)
    return {"name": name, "ret": case["ret"]} | {k: case[k] for k in ("fakes", "imports") if k in case} | more


def inputs(name):
    return next(c for m in (faithful, camera, look, timers) for c in m.CASES if c["name"] == name)["inputs"]


def moved(w):
    args = look.update(look=(0.1, -0.2), last=(0.05, 0.1), mouse=1)(w)
    w.write(args[0] + 0xE6, b"\1")
    return args


ANGLES, VECTOR, GROUND = (c["name"] for c in faithful.CASES[:3])
# without a time constant, and a frame time whose inverse is exact
AT_ONCE = [i for i in faithful.DAMP if i[3][1] == 0 and i[4][1] in (0.0, 2.0)]
CASES = [
    like(ANGLES, check=damp(ANGLES), same=AT_ONCE),
    like(VECTOR, check=damp(VECTOR), same=AT_ONCE),
    like(GROUND, check=damp(GROUND, True), same=[i for i in faithful.SMOOTH if i[4] or i[2][1] == 0 and i[3][1] in (0.0, 2.0)]),
    like(OFFSET, check=camera_offset, same=[camera.scene(camera.modifiers(0, (1, 2, 3), (0, 0, 0), 0.1))]),
    like(SPEED, check=angular_speed),
    like(DESPAWN, check=despawning, same=[lambda w, g=g: [timers.timer(w)] and faithful.spawns(g, 0)(w) for g in ([], [3])]),
    {"name": RAGDOLL, "ret": "void", "fakes": RAGDOLL_FAKES, "check": ragdoll},
    like(OBSTRUCTION, check=obstruction),
    like(LOOK, check=stick, same=[moved]),
    like(TARGETS, check=first_target, same=inputs(TARGETS)[:4] + inputs(TARGETS)[6:9]),
    like(EXPIRE, check=expire),
]
