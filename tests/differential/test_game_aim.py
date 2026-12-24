"""code/game/pawn/pawninputlistener.cpp: what happens to a look action before ProcessLook, and the listener's update"""
import random
import struct

import test_game_look as look
from test_game_look import FAKES as LOOK_FAKES, LISTENER, WORLD, f32, recorded, world_qword

rng = random.Random(5)
CASES = []
THRESHOLD, FACTOR, INPUTS, TERMINAL, USED = (0x5FF120 + 0x10 * i for i in range(5))  # virtual functions
GADGET, GADGET_PROPERTIES, PROPERTIES, IRONSIGHT, ANSWER = 8, 9, 10, 11, 12  # places in WORLD


def helpers(r):
    r.m.calls.append(("ApplyAimingHelpers", r.arg(1), r.f32(2), r.read(r.arg(3), 4), r.read(r.arg(4), 4), r.arg(5) & 0xFF))
    for i, by in ((3, 0.25), (4, -0.5)):
        r.write(r.arg(i), struct.pack("<f", struct.unpack("<f", r.read(r.arg(i), 4))[0] + by))


def update(name):
    def fn(r):
        r.m.calls.append((name, r.f32(1)))
        return r.m.u64(WORLD + 8 * ANSWER)
    return fn


FAKES = LOOK_FAKES | {
    "?GetEquippedGadget@CInventoryViewPawn@@QEBAPEAVCGadget@@XZ": recorded("GetEquippedGadget", GADGET, 8),
    "?GetProperties@CGadget@@QEAAPEAVCGadgetPropertiesCommon@@XZ": world_qword(GADGET_PROPERTIES),
    "?GetProperties@CWeapon@@QEBAPEBVCWeaponPropertiesCommon@@XZ": world_qword(PROPERTIES),
    "?GetIronsightFOV@CWeapon@@QEBAAEAVCPawnFOV@@XZ": world_qword(IRONSIGHT),
    f"?ApplyAimingHelpers{LISTENER}AEAAXPEAVCWeapon@@MAEAM1_N@Z": helpers,
    f"?InitAimAssistSettings{LISTENER}AEAAXXZ": recorded("InitAimAssistSettings", ANSWER, 8),
    f"?FindFocusFireFlickAimTarget{LISTENER}AEAA_N_N@Z": recorded("FindTarget", ANSWER, 8, 1),
    f"?UpdateLook{LISTENER}AEAAXM@Z": update("UpdateLook"),
    f"?UpdateSpeed{LISTENER}AEAAXM@Z": update("UpdateSpeed"),
    f"?UpdateCameraOffset{LISTENER}AEAAXM@Z": update("UpdateCameraOffset"),
    f"?UpdateDelayedJump{LISTENER}AEAAXM@Z": update("UpdateDelayedJump"),
    f"?UpdateVehicle{LISTENER}AEAA_NXZ": recorded("UpdateVehicle", ANSWER, 8),
    f"?UpdateReviveSpam{LISTENER}AEAAXXZ": recorded("UpdateReviveSpam", ANSWER, 8),
    "?GetInstance@CGamerProfileManager@@SAPEAV1@XZ": world_qword(13),
    THRESHOLD: lambda r: ("f", 0.3), FACTOR: lambda r: ("f", 0.4), USED: world_qword(ANSWER),
    INPUTS: world_qword(14), TERMINAL: recorded("Terminal", ANSWER, 8)}


def scene(w, gadget=None, weapon=1, mounted_class=0, can_flick=(0, 0), percent=0.0, network=0, intuition=0.0, used=0,
          marksman=0, drives=0, desired=0, busy=0, flick=(0, 0), target=0, accelerate=1, iron_accelerates=1, mode=1,
          params=1, terminals=1, pawn=1, helper_range=(0.2, 0.6), last=(0.1, 0.05), frame=0.0166, sprint=0, attached=1,
          profile=1, wingsuit=0.0, answer=0, **more):
    """test_game_look's listener with what aim assistance reads as well"""
    listener = look.scene(w, recoil=0.0 if weapon else None, intuition=intuition, accelerated=last, skill_flags=sprint, **more)
    me = w.m.u64(listener + 0x188)
    skills = w.m.u64(me + 0x70) + 0x1E0
    w.write(skills + 8, bytes([busy]))
    w.write(skills + 0x80, b"\x01")
    w.write(skills + 0x140, struct.pack("<7f", 0.9, 0.8, 0.7, 1.1, 0.6, 0.5, 0.75))
    w.write(skills + 0x17C, bytes([desired]))
    w.write(skills + 0x19A, bytes([marksman]))
    w.write(skills + 0x1EF, bytes([drives]))
    w.write(me + 0xC0, struct.pack("<Q", 0x123000 if attached else 0))

    vtable = w.alloc(bytes(0x160) + struct.pack("<Q", USED))
    if weapon:
        w.u64(w.m.u64(WORLD + 8), vtable)
    properties = bytearray(0x1180)
    properties[0x430], properties[0x431], properties[0x117C] = *can_flick, mounted_class
    config = w.alloc(bytes(0x100))
    w.write(WORLD + 64, struct.pack(
        "<7Q", 0 if gadget is None else 0x6000, w.alloc(bytes(0x3C) + struct.pack("<I", gadget or 0)), w.alloc(bytes(properties)),
        w.alloc(bytes(0x10) + struct.pack("<f", percent) + bytes(28)), answer,
        w.alloc(bytes(0x40) + struct.pack("<Q", w.alloc(bytes(0xB8) + struct.pack("<Q", config)) if profile else 0)),
        w.alloc(struct.pack("<12fB3xff", *(0.5 + 0.25 * i for i in range(12)), iron_accelerates, 3.0, 4.0))))
    # which category is the binoculars'; the statics that hold their name are made already
    w.write(w.va("?m_categoryList@CGadgetPropertiesCommon@@0PAVCNoCaseStringID@@A"), struct.pack("<3I", 1, 0x2D75C554, 2))
    for guard, name in ((0x182D29468, 0x182D29464), (0x182D2917C, 0x182D29178)):
        w.u32(guard, 1)
        w.u32(name, 0x2D75C554)
    w.u64(w.va("?ms_instance@CGameControllerManager@@1PEAV1@EA"), w.alloc(bytes(8) + bytes([network]) + bytes(7)))
    w.u64(w.va("?ms_instance@IGameModeManager@@1PEAV1@EA"), w.alloc(bytes(0xB0) + bytes([mode]) + bytes(15)))
    for service, slot, function in (("CWeaponsService", 0, 0), ("CPlayerParamsService", 0x4E0, INPUTS)):
        table = bytearray(0x4E8)
        struct.pack_into("<Q", table, 0x138, THRESHOLD)
        struct.pack_into("<Q", table, 0x178, FACTOR)
        struct.pack_into("<Q", table, 0x4E0, INPUTS)
        w.u64(w.va(f"?ms_currentGameModeInstance@{service}@@0PEAV1@EA"),
              w.alloc(struct.pack("<Q", w.alloc(bytes(table)))) if params else 0)
    terminal = w.alloc(struct.pack("<Q", w.alloc(struct.pack("<QQ", 0, TERMINAL))))
    w.u64(w.va("?ms_instance@CTerminalManager@@1PEAV1@EA"),
          w.alloc(struct.pack("<QQQ", 0, w.alloc(struct.pack("<Q", terminal if terminals != 2 else 0)), terminals)))
    timer = w.m.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"))
    w.write(timer + 0x48, struct.pack("<d", frame))

    w.write(listener + 0x21, bytes([accelerate]))
    w.write(listener + 0x34, struct.pack("<2f", *helper_range))
    w.write(listener + 0x4C, bytes(flick))
    w.u64(listener + 0x90, w.alloc(struct.pack("<QI4xQ", 9, 4, target)))
    w.write(listener + 0x114, struct.pack("<f", wingsuit))
    if not pawn:
        w.u64(listener + 0x188, 0)
    return listener


def case(name, ret, inputs):
    fakes = {k: v for k, v in FAKES.items() if k != name}
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "fakes": fakes, "imports": look.IMPORTS})


WEAPONS = [dict(), dict(weapon=0), dict(weapon=0, gadget=1), dict(weapon=0, gadget=0), dict(gadget=1), dict(mounted_class=1),
           dict(used=1, answer=1), dict(answer=1), dict(iron=1), dict(percent=0.4), dict(percent=0.4, iron=1), dict(percent=1.0),
           dict(percent=1e-6), dict(percent=5e-7), dict(percent=0.7, network=1), dict(percent=0.9, network=1),
           dict(percent=1.0, intuition=0.5), dict(percent=0.5, intuition=1.0), dict(percent=0.5, intuition=-0.5)]
case(f"?GetWeaponLookSensitivity{LISTENER}AEAAXAEAM0_N@Z", "void", [
    (lambda w, o=o, m=m: [scene(w, **o), bytes(4), bytes(4), m]) for o in WEAPONS for m in (0, 1)] + [
    (lambda w, p=rng.random(), i=rng.random(), m=m: [scene(w, percent=p, intuition=i), bytes(4), bytes(4), m])
    for m in (0, 1) for _ in range(30)])
case(f"?InIronsightTransition{LISTENER}AEAA_NXZ", "bool", [
    (lambda w, p=p, b=b, i=i, r=r, g=g: [scene(w, percent=p, busy=b, iron=i, helper_range=r, weapon=g)])
    for p in (0.0, 0.2, 0.3, 0.99, 1.0, 1.5) for b in (0, 0x40, 0xBF) for i in (0, 1) for r in ((0.2, 0.6), (0.2, 1.0))
    for g in (0, 1)])

VALUES = [(0.0, 0.0), (0.3, 0.0), (0.0, -0.31), (-0.2, 0.2), (0.4, 0.0), (0.4, 0.5), (0.01, 0.0), (0.05, 0.0), (0.0, 0.049)]


def flick(value, **o):
    x, y = value
    length = (x * x + y * y) ** 0.5
    return lambda w: [scene(w, **o), ("f", 7.0), ("f", 8.0), ("f", x), ("f", y), ("f", length), 0]


case(f"?TestFocusFireFlickInputs{LISTENER}AEAAXMMMMMAEAUSContext@ITerminalInputListener@@@Z", "void", [
    flick(v, **o) for v in VALUES for o in (dict(), dict(flick=(1, 0)), dict(wheels=(1, 0, 0)))])


def axis(value, mouse, used=2, **o):
    return lambda w: [scene(w, **o), struct.pack("<6fI", *value, 5.0, 6.0, 7.0, 8.0, used), 0, mouse]


FOCUS = dict(can_flick=(1, 1), marksman=1)
OPTIONS = WEAPONS + [
    dict(pawn=0), dict(mode=0), dict(params=0), dict(terminals=0), dict(terminals=2), dict(mounted=5), dict(accelerate=0),
    dict(iron=1, iron_accelerates=0), dict(percent=0.4, iron_accelerates=0), FOCUS, FOCUS | dict(target=0x5000),
    FOCUS | dict(flick=(0, 1)), FOCUS | dict(marksman=0, flick=(1, 0)), FOCUS | dict(can_flick=(0, 1), flick=(1, 0)),
    FOCUS | dict(can_flick=(1, 0), flick=(1, 0)), FOCUS | dict(can_flick=(1, 0), iron=1), FOCUS | dict(drives=1),
    FOCUS | dict(drives=1, desired=1), dict(drives=1), dict(drives=1, desired=1), dict(desired=1),
    FOCUS | dict(iron=1, busy=0x40, percent=0.5, flick=(1, 0)), FOCUS | dict(iron=1, busy=0x40, percent=0.1), dict(frame=0.0)]
case(f"?AimAssist{LISTENER}AEAAXAEAVCInputAxisValue@@AEAUSContext@ITerminalInputListener@@_N@Z", "void", [
    axis(v, m, **o) for o in OPTIONS for v in VALUES[:4] for m in (0, 1)] + [
    axis(VALUES[3], m, used=n, **o) for n in (0, 1, 3) for m in (0, 1) for o in (dict(), dict(weapon=0, gadget=1))])

UPDATES = [dict(), dict(pawn=0), dict(attached=0), dict(profile=0), dict(sprint=1), dict(frame=0.0, sprint=1), dict(mounted=5),
           dict(answer=1), dict(wingsuit=0.01), dict(wingsuit=0.5), dict(wingsuit=0.0166), dict(wingsuit=-1.0),
           dict(wheels=(0, 1, 0)), dict(wheels=(1, 0, 1))]
case(f"?UpdateTerminalListener{LISTENER}UEAAXAEAUSContext@ITerminalInputListener@@_N@Z", "void", [
    (lambda w, o=o, b=b: [scene(w, **o), 0, b]) for o in UPDATES for b in (0, 1)])
