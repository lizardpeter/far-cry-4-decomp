"""P0032"""
import math
import random
import struct

import test_physics_timestep as faithful
from session import Session

STEP, FIXED = faithful.NAME, "?GetFixedStepTime@CPhysWorld@@QEBAMXZ"
INTERPOLATE = "?UpdateTransformInterpolation@CVehiclePhysComponent@@IEAAXMAEAV?$ndVec_tpl@M$02@@AEAV?$Quaternion4@M@Gear@@@Z"
WORLD = "?ms_instance@CPhysWorld@@1PEAV1@EA"
FPS = (30, 60, 144, 240, 480, 1000)
state = {"fixed": None}


def frames(fps, seconds=1.0, jitter=0.0):
    rng = random.Random(4)
    return [rng.uniform(1 - jitter, 1 + jitter) / fps for _ in range(round(fps * seconds))]


def steps(s, impl, dt, original):
    """The steps one frame takes"""
    s.run(STEP, [impl, ("f", dt)], original=original)
    return [struct.unpack("<f", c[2])[0] for c in s.m.calls if "IterateOnce" in str(c[0])]


def exact(call):
    for fps in FPS:
        for jitter in (0.0, 0.08):
            with Session(call) as s:
                impl, real, simulated, taken = faithful.world(s.w), 0.0, 0.0, []
                for dt in frames(fps, jitter=jitter):
                    got = steps(s, impl, dt, False)
                    taken += got
                    real, simulated = real + dt, simulated + sum(got)
                    behind = real - simulated
                    assert -1e-5 < behind < (0.0025 if fps > 350 else 2e-5), f"{fps} fps: the physics is {behind * 1e3:.3f} ms behind"
                    assert not got or max(got) - min(got) < 1e-6
                assert abs(simulated - real) < 0.0025
                assert max(taken) < 1.11 / 60 and min(taken) > 0.0024, f"{fps} fps: steps of {min(taken)} to {max(taken)}"
                assert s.f32(impl + 0x210) == struct.unpack("<f", struct.pack("<f", 1 / 60))[0], "the setting should stay"
    # 60 fps, wavering: one step in every frame. Steps at 30 fps are the original's.
    with Session(call) as s:
        impl = faithful.world(s.w)
        assert all(len(steps(s, impl, dt, False)) == 1 for dt in frames(60, jitter=0.05))
    with Session(call) as s:
        impl = faithful.world(s.w)
        assert all(len(steps(s, impl, dt, False)) == 2 for dt in frames(30))
    # The original's uneven progress
    with Session(call) as s:
        impl = faithful.world(s.w)
        got = [sum(steps(s, impl, dt, True)) for dt in frames(144)]
        assert max(got[20:]) - min(got[20:]) > 0.0015, "the original should move by uneven steps at 144 fps"
    # A time that needs more than the most steps allowed goes the original's way.
    both = []
    for original in (True, False):
        with Session(call) as s:
            impl = faithful.world(s.w)
            both.append((steps(s, impl, 0.25, original), s.f32(impl + 0x20C)))
    assert both[0] == both[1] and len(both[0][0]) == 12
    with Session(call) as s:
        impl = faithful.world(s.w, rest=0.001)
        assert not steps(s, impl, 0.0, False) and s.f32(impl + 0x20C) == s.f32(impl + 0x20C), "a pause"


def vehicle(call):
    """The game's own interpolation over our steps: a vehicle at a steady 30 m/s is shown at a steady 30 m/s."""
    for fps in (30, 60, 144, 240, 480, 1000):
        for ours in (True, False):
            with Session(call) as s:
                state["fixed"] = None
                state["fixed"] = s.run(FIXED, [physworld(s, faithful.world(s.w))], "float") if ours else 1 / 60
                impl = faithful.world(s.w)
                s.w.u64(s.w.va(WORLD), physworld(s, impl))
                part = s.w.alloc(0x240)
                s.w.write(part + 0x1D8, struct.pack("<QQQ", part + 0x1D8, part + 0x1D8, 0))
                s.w.u8(part + 0x1F8, 1)
                pos, quat = s.w.alloc(16), s.w.alloc(struct.pack("<4f", 0, 0, 0, 1))
                real = physics = 0.0
                lags = []
                for dt in frames(fps, 0.4, 0.05):
                    physics += sum(steps(s, impl, dt, not ours))
                    real += dt
                    s.w.write(pos, struct.pack("<fff", 30 * physics, 0, 0))
                    s.w.write(quat, struct.pack("<4f", 0, 0, 0, 1))
                    s.run(INTERPOLATE, [part, ("f", dt), pos, quat], original=True)
                    lags.append(real - s.f32(pos) / 30)
                lags = lags[len(lags) // 4:]
                expect = 0.0025 if ours else 1 / 60
                assert all(abs(x - expect) < 2e-5 for x in lags), f"{fps} fps: shown {min(lags) * 1e3} to {max(lags) * 1e3} ms late"


def physworld(s, impl):
    va = s.w.alloc(0x140)
    s.w.u64(va + 0xC0, impl)
    return va


def fixed(r):
    return NotImplemented if state["fixed"] is None else ("f", state["fixed"])


def vehicle_case(call):
    try:
        vehicle(call)
    finally:
        state["fixed"] = None


FAKES = faithful.FAKES | {FIXED: fixed}
IMPORTS = {"acosf": lambda r: ("f", math.acos(r.f32(0)))}
CASES = [
    {"name": STEP, "ret": "void", "fakes": faithful.FAKES, "check": exact,
     "same": [faithful.step(dt, rest=r) for dt in (0.0, 0.001, 0.25) for r in (0.0, 0.0005)]},
    {"name": FIXED, "ret": "float", "fakes": FAKES, "imports": IMPORTS, "check": vehicle_case},
]
