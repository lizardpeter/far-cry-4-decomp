"""code/game/weapons/weapon.cpp, code/game/pawn/equipment/equipmentbase.cpp: the trigger, whether a shot is possible, and what others ask of a weapon"""
import itertools
import random
import struct

from test_game_look import WORLD

rng = random.Random(100)
CASES = []
W, I, E = "@CWeapon@@", "@SWeaponImpl@CWeapon@@", "@CEquipmentBase@@"
SPECIAL = (0x21E3C14B, 0xA9FC2652, 0x6D07A7C0)  # single, full auto, prepare
CODE = 0x5FF200  # one address for each virtual function that is a stand-in
STRATEGY = {0x48: "CanUse", 0x50: "PrepareToUse", 0x70: "GetUseSignal", 0x80: "StopUse", 0xC8: "OnClipAmmoChanged",
            0xD0: "PreStopUse", 0xF0: "UsesAmmo", 0x108: "SetWeaponPrepared", 0x138: "GetNoUseWhenRunningSignal",
            0x150: "GetModifiedReticuleSpread", 0x198: "FiresInBursts", 0x1A0: "GetBurstLength", 0x1A8: "UnableToContinue"}
WEAPON = {0x138: "GetUseRate", 0x1A0: "GetBusyDuration", 0x1B8: "CanUseWhenRunning"}
SERVICE = {0x400: "OnTriggerReleased"}
FLOATS = {"GetModifiedReticuleSpread", "GetUseRate", "GetBusyDuration"}
QUESTIONS = ["IsAI", "IsFocusedOn", "IsBehindCover", "HasClearedCover", "IsHosting", "HasUnlimitedAmmo", "InProgress", "HasAmmo"]
ANSWERS = {n: WORLD + 8 * i for i, n in enumerate([*STRATEGY.values(), *WEAPON.values(), *QUESTIONS, "Pawn", "Skills", "Network",
                                                  "Attachment", "InventoryView", "Ammo", "ClipSize"])}
assert max(ANSWERS.values()) < 0x600000


def pack(*x):
    return struct.pack(f"<{len(x)}f", *x)


def answer(name, *widths, value=None):
    """A stand-in that notes its arguments and gives what the scene says."""
    def fn(r):
        r.m.calls.append((name, *(r.m.canon(r.arg(n)) & ((1 << 8 * k) - 1) for n, k in enumerate(widths))))
        raw = r.m.u64(ANSWERS[value or name])
        return ("f", struct.unpack("<f", struct.pack("<I", raw))[0]) if name in FLOATS else raw
    return fn


def address(i, slot):
    return CODE + 0x100 * i + slot // 8 * 2


def signal(r):
    r.m.calls.append(("Signal", r.arg(0), r.read(r.arg(1), 4) if r.arg(1) >> 32 or r.arg(1) > 0x100000 and r.arg(1) < 0x200000
                      else struct.pack("<I", r.arg(1))))


def bonus(r):
    r.m.calls.append(("GetBonus2", r.arg(0), r.arg(1), r.arg(2) & 0xFFFFFFFF, r.f32(3), r.arg(4) & 0xFF))
    return "f", r.f32(3) * 0.75 + 0.01 * (r.arg(2) & 0xFF)


def event(r):  # an event sent to an entity: its bytes, but not the padding
    e = r.read(r.arg(1), 0x20) if r.arg(1) < 0x200000 else b""
    r.m.calls.append(("OnEvent", r.arg(0), r.m.canon(struct.unpack_from("<Q", e)[0]) if e else r.arg(1), e[0xC:0x15], e[0x16:]))


def component(r):  # by the id asked for
    r.m.calls.append(("GetComponent", r.arg(0), r.read(r.arg(1), 4)))
    return r.m.u64({b"PAWN": ANSWERS["Pawn"], b"NETW": ANSWERS["Network"], b"ATTA": r.arg(0) + 0x78}[r.read(r.arg(1), 4)])


def hierarchy(tag):  # class info whose every id is `tag`
    return lambda r: r.m.u64(0x5FF700 + {"PAWN": 0, "NETW": 8, "ATTA": 16}[tag])


FAKES = {
    "?GetComponent@CEntity@@QEBAPEAVCEntityComponent@@AEBVCStringID@@@Z": component,
    "?GetClassHierarchyInfo@CPawn@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": hierarchy("PAWN"),
    "?GetClassHierarchyInfo@CPawnNetworkComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": hierarchy("NETW"),
    "?GetClassHierarchyInfo@CWeaponAttachmentComponent@@SAPEBUSHierarchyInfo@CDynamicType@@XZ": hierarchy("ATTA"),
    "?GetSkills@CPawn@@QEAAAEAVCPawnSkills@@XZ": answer("GetSkills", 8, value="Skills"),
    "?GetInventoryView@CPawn@@QEAAPEAVCInventoryViewPawn@@XZ": answer("GetInventoryView", 8, value="InventoryView"),
    "?IsAI@CPawn@@QEBA_NXZ": answer("IsAI", 8), "?IsBehindCover@CPawn@@QEBA_NXZ": answer("IsBehindCover", 8),
    "?HasClearedCover@CPawn@@QEBA_NXZ": answer("HasClearedCover", 8),
    "?TryAbortHealing@CPawn@@QEAAXXZ": lambda r: r.m.calls.append(("TryAbortHealing", r.arg(0))),
    "?IsFocusedOn@CTerminalManager@@QEAA_NAEBV?$TEntityHandle@VCEntity@@@@@Z": answer("IsFocusedOn", 8, 8),
    "?IsHostingCurrentSession@CSessionManager@@QEBA_NXZ": answer("IsHosting", 8),
    "?HasUnlimitedAmmo@CInventoryViewPawn@@QEBA_NXZ": answer("HasUnlimitedAmmo", 8),
    "?GetAmmo@CInventoryViewPawn@@QEAAHAEBVCNoCaseStringID@@W4ESpecialAmmoType@@@Z": answer("GetAmmo", 8, 8, 4, value="Ammo"),
    "?HasAmmo@CInventoryViewWeapon@@QEAA_NAEBVCNoCaseStringID@@W4ESpecialAmmoType@@@Z": answer("HasAmmo", 8, 8, 4),
    "?GetMaxAmmoInClip@SWeaponImpl@CWeapon@@QEAAHXZ": answer("GetMaxAmmoInClip", 8, value="ClipSize"),
    "?GetGameRules@CGameModeManager@@QEBAPEAVCGameRules@@XZ": lambda r: 0x7100,
    "??$Query@VCGRQueryIsGameInProgress@@@CGameRules@@QEAA_NPEAVCGRQueryIsGameInProgress@@@Z": answer("InProgress", 8, 8),
    "?Signal@CGOStateMachineDriver@@QEAAXVCStringID@@@Z": signal,
    "?SetEventName@CBaseEvent@@QEAAXPEBD@Z": lambda r: r.m.calls.append(("SetEventName", r.cstr(1))) or r.write(r.arg(0) + 8, b"\7\0\0\0"),
    "?GetBonus2@CBonusPlanOwner@@IEBAMPEAV1@W4EBonusAttribute@@M_N@Z": bonus,
    "?Update@SWeaponImpl@CWeapon@@QEAAXM@Z": lambda r: r.m.calls.append(("Update", r.arg(0), r.f32(1))),
    "?Shoot@SWeaponImpl@CWeapon@@QEAAXPEAVCPawn@@@Z": lambda r: r.m.calls.append(("Shoot", r.arg(0), r.arg(1))),
    0x5FF1E0: event, 0x5FF1E2: lambda r: 0x7700,
} | {address(0, o): answer(n, 8, *((8,) if n in ("GetUseSignal", "GetNoUseWhenRunningSignal", "StopUse", "PreStopUse", "PrepareToUse") else ()))
     for o, n in STRATEGY.items()} | {address(1, o): answer(n, 8) for o, n in WEAPON.items()} | {
    address(2, 0x400) - 0x80: lambda r: r.m.calls.append(("OnTriggerReleased", r.arg(0), r.f32(1)))}
GUARDS = ["??_B?1??NotifyTriggerPressed@SWeaponImpl@CWeapon@@QEAAXPEAVCPawn@@@Z@51", 0x182D2AC78, 0x182D2A944]
STATICS = {0x182D2A95C: 0x121ADE93, 0x182D2AC74: 0x8A9DC643, 0x182D2AC70: 0x45009466, 0x182D2A940: 0x7F9000CF}


class Scene:
    """A weapon in a pawn's hands. `answers`: what the stand-ins give."""

    def __init__(self, w, wielded=1, mode=1, strategy=0, ads=0, percent=0.0, networked=0, game_mode=1, now=100.0, frame=1 / 60,
                 attachments=(), impl=(), props=(), weapon=(), skills=(), pawn=(), simulated=None, no_strategy=0, slow=1.0, **answers):
        self.w = w
        table = lambda i, slots: w.alloc(b"".join(  # noqa: E731
            struct.pack("<Q", address(i, o) if o in slots else 0xBAD) for o in range(0, 0x1C8, 8)))
        entity_vtable = w.alloc(bytes(0x58) + struct.pack("<Q", 0x5FF1E0))
        entity = lambda: w.alloc(struct.pack("<QQ", entity_vtable, 0x51) + bytes(0x100))  # noqa: E731
        handle = lambda e: w.alloc(struct.pack("<QI4xQ", 0x51, 3, e))  # noqa: E731
        self.skills = w.alloc(bytes(0x200))
        w.u8(self.skills + 0x17D, ads)
        self.pawn_entity = entity()
        self.pawn = w.alloc(struct.pack("<QQ", w.alloc(bytes(0x100) + struct.pack("<Q", 0x5FF1E2)), handle(self.pawn_entity)) + bytes(0xD0))
        self.props = w.alloc(bytes(0x1200))
        w.write(self.props + 0x68, struct.pack("<2xBx", 0))
        self.impl = w.alloc(bytes(0x480))
        self.strategy = w.alloc(struct.pack("<Q", table(0, STRATEGY)) + bytes(0x40))
        self.weapon = w.alloc(struct.pack("<QQ", table(1, WEAPON), handle(entity())) + bytes(0x100))
        w.u64(self.weapon + 0x78, handle(self.pawn_entity if wielded else 0))
        w.u64(self.weapon + 0xA0, self.impl)
        w.u64(self.impl + 0x60, self.weapon)
        w.u64(self.impl + 0x68, self.props)
        w.u64(self.impl + 0x120, 0 if no_strategy else self.strategy)
        w.write(self.impl + 0x78, pack(80.0, 100.0, -1.0))
        w.f32(self.impl + 0x3C0, percent)
        w.u32(self.impl + 0x104, 5)
        w.write(self.props + 0x70, struct.pack("<ifB3xf", mode, 600.0, 1, 0.0))
        w.f32(self.props + 0x88, 0.15)
        w.u32(self.props + 0x1BC, strategy)
        w.u32(self.props + 0x1EC, 0x1234)
        for at, data in props:
            w.write(self.props + at, data)
        for at, data in impl:
            w.write(self.impl + at, data)
        for at, data in weapon:
            w.write(self.weapon + at, data)
        for at, data in skills:
            w.write(self.skills + at, data)
        for at, data in pawn:
            w.write(self.pawn + at, data)
        list_ = b""
        for fitted, on, recoil in attachments:
            c = w.alloc(bytes(0x5C) + bytes([on, 0, 0, 0]) + pack(recoil[0], 0, 0, 0, recoil[1], *[0] * 8, recoil[2]) + bytes(0x40))
            list_ += bytes(0x10) + struct.pack("<Q", handle(w.alloc(bytes(0x78) + struct.pack("<Q", c if fitted > 1 else 0)) if fitted else 0)) + bytes(0xE8)
        w.write(self.impl + 0x428, struct.pack("<QI", w.alloc(list_) if list_ else 0, len(attachments)))

        network = 0 if simulated is None else w.alloc(bytes(0x5C0) + bytes([simulated]))
        values = dict.fromkeys(ANSWERS, 0) | {"CanUse": 1, "UsesAmmo": 1, "HasClearedCover": 1, "IsFocusedOn": 1, "ClipSize": 30,
                                              "GetUseRate": 600.0, "GetBusyDuration": 0.1, "GetModifiedReticuleSpread": 1.75,
                                              "GetUseSignal": 0x7300, "GetNoUseWhenRunningSignal": 0x7340, "InventoryView": 0x7400,
                                              "InProgress": 1, "CanUseWhenRunning": 1}
        assert set(answers) <= set(values), answers
        values |= answers | {"Pawn": self.pawn, "Skills": self.skills, "Network": network}
        for n, v in values.items():
            w.write(ANSWERS[n], pack(v) + bytes(4) if n in FLOATS else struct.pack("<Q", v & (1 << 64) - 1))
        for i, tag in enumerate((b"PAWN", b"NETW", b"ATTA")):
            w.u64(0x5FF700 + 8 * i, w.alloc(struct.pack("<QQ", 0, 16) + tag * 16))
        for g in GUARDS:
            w.u32(g if isinstance(g, int) else w.va(g), 3)
        for a, v in STATICS.items():
            w.u32(a, v)
        w.u64(w.va("?ms_instance@CGameControllerManager@@1PEAV1@EA"), w.alloc(bytes(8) + bytes([networked]) + bytes(7)))
        w.u64(w.va("?ms_instance@CSessionManager@@1PEAV1@EA"), 0x7200)
        w.u64(w.va("?ms_instance@CTerminalManager@@1PEAV1@EA"), 0x7000)
        w.u64(w.va("?ms_instance@IGameModeManager@@1PEAV1@EA"), w.alloc(bytes(0xB0) + bytes([game_mode]) + bytes(7)))
        service = w.alloc(struct.pack("<Q", w.alloc(bytes(0x400) + struct.pack("<Q", address(2, 0x400) - 0x80))))
        w.u64(w.va("?ms_currentGameModeInstance@CWeaponsService@@0PEAV1@EA"), service)
        timer = w.alloc(bytes(0xB0))
        w.write(timer + 0x38, struct.pack("<ddd", now, now, frame * slow))
        w.write(timer + 0x60, struct.pack("<d", slow))
        w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), timer)


def scene(args, **how):
    return lambda w: args(Scene(w, **how))


def case(name, ret, args, hows, **extra):
    CASES.append({"name": name, "ret": ret, "inputs": [scene(args, **h) for h in hows], "fakes": FAKES} | extra)


byte = lambda at, v: (at, bytes([v]))  # noqa: E731
i32 = lambda at, v: (at, struct.pack("<i", v))  # noqa: E731
f32 = lambda at, v: (at, pack(v))  # noqa: E731
of = lambda who, *a: lambda s: [getattr(s, who), *a]  # noqa: E731
with_pawn = lambda who, *a: lambda s: [getattr(s, who), s.pawn, *a]  # noqa: E731

# --- the trigger
TRIGGER = [dict(impl=[byte(0x24B, pressed), byte(0x24C, wait)], props=[f32(0x88, threshold), byte(0x78, controls)], FiresInBursts=burst,
                UnableToContinue=unable, now=now)
           for pressed, wait, threshold, controls, burst, unable, now in (
               (0, 0, .15, 1, 0, 0, 5.0), (1, 0, .15, 1, 0, 0, 5.0), (0, 1, .15, 1, 0, 0, 5.0), (1, 1, .12, 0, 0, 0, 7.25), (1, 0, .5, 1, 1, 0, 9999.125),
               (1, 1, .5, 0, 1, 1, 5.0), (0, 0, .5, 1, 0, 1, 5.0), (1, 0, .9, 0, 0, 1, 0.0))]
CASES.append({"name": "?UpdateTrigger" + I + "QEAAXPEAVCPawn@@M@Z", "ret": "void", "fakes": FAKES, "inputs": [
    scene(lambda s, v=v: [s.impl, s.pawn, ("f", v)], **h) for h in TRIGGER for v in (0.0, 0.0499, 0.05, 0.1, 0.15, 0.151, 0.3999, 0.4, 0.45, 0.6, 1.0)]})
CASES.append({"name": "?UpdateTrigger" + W + "QEAAXPEAVCPawn@@M@Z", "ret": "void", "fakes": FAKES, "inputs": [
    scene(lambda s, v=v: [s.weapon, s.pawn, ("f", v)], **h) for h in TRIGGER[:3] for v in (0.0, 0.1, 1.0)]})
case("?NotifyTriggerPressed" + I + "QEAAXPEAVCPawn@@@Z", "void", with_pawn("impl"), TRIGGER[:4])
case("?NotifyTriggerReleased" + I + "QEAAXPEAVCPawn@@@Z", "void", with_pawn("impl"), TRIGGER)

# --- whether a shot is possible
AIMING = [dict(ads=a, percent=p) for a in (0, 1) for p in (0.0, 0.001, 0.5, 0.999, 1.0)]
case("?IsInIronsightTransition" + I + "QEAA_NPEAVCPawn@@@Z", "bool", with_pawn("impl"), AIMING)
case("?IsInSimulationMode" + I + "QEBA_NXZ", "bool", of("impl"), [{}, dict(simulated=0), dict(simulated=1), dict(wielded=0, simulated=1)])
EMPTY = dict(impl=[i32(0x104, 0)])
SHOTS = [{}, dict(no_strategy=1), dict(CanUse=0), dict(impl=[f32(0x78, 0.0)]), dict(impl=[f32(0x78, -1.0)]), dict(impl=[byte(0x24A, 1)]),
         dict(impl=[i32(0xF8, 1)]), dict(impl=[i32(0xF8, -1)]), dict(wielded=0), dict(skills=[byte(8, 8)]), dict(skills=[byte(8, 0xF7)]),
         dict(pawn=[byte(0x8E, 1)]), dict(pawn=[byte(0x8E, 1)], IsAI=1)]
SHOTS += [dict(weapon=[f32(0x80, t)], props=[byte(0x78, c)], frame=f) for c in (0, 1) for f in (1 / 30, 1 / 500)
          for t in (99.0, 100.0, 100.0009, 100.0011, 100.01, 100.0166, 100.0167, 100.1)]
SHOTS += [dict(IsBehindCover=1, HasClearedCover=c, networked=n, IsFocusedOn=o, props=[byte(0x117C, m), byte(0x416, t), byte(0x414, 1)], **AIMING[a])
          for c, n, o, m, t, a in itertools.product((0, 1), (0, 1), (0, 1), (0, 1), (0, 1), (0, 2))]
SHOTS += [EMPTY | dict(IsAI=ai, networked=n, IsFocusedOn=o, IsHosting=h, simulated=s)
          for ai, n, o, h, s in itertools.product((0, 1), (0, 1), (0, 1), (0, 1), (None, 0, 1))]
SHOTS += [EMPTY | dict(strategy=st, UnableToContinue=u, HasUnlimitedAmmo=x, Ammo=a, UsesAmmo=us)
          for st, u, x, a, us in itertools.product((0, 7, 11), (0, 1), (0, 1), (0, 9), (0, 1))]
SHOTS += [dict(UnableToContinue=1), dict(impl=[i32(0x104, -1)])]
SHOTS += [dict(mode=m, impl=[byte(0x24D, p)], simulated=s, props=[byte(0x414, t)], IsFocusedOn=o, **AIMING[a])
          for m, p, s, t, o, a in itertools.product((0, 1, 2), (0, 1), (None, 1), (0, 1), (0, 1), (0, 2))]
CASES.append({"name": "?CanShoot" + I + "QEAA_NM_N@Z", "ret": "bool", "fakes": FAKES, "inputs": [
    scene(lambda s, v=v, n=n: [s.impl, ("f", v), n], **h) for h in SHOTS for v, n in ((0.0, 0), (0.0, 1))] + [
    scene(lambda s, v=v: [s.impl, ("f", v), 0], weapon=[f32(0x80, 100.2)]) for v in (0.1, 0.19, 0.2, 0.3)]})
case("?CanUse" + W + "UEAA_NM@Z", "bool", of("weapon", ("f", 0.0)), [{}, dict(CanUse=0), dict(CanUseWhenRunning=0), EMPTY])
case("?SendNoMoreAmmoSignalIfUnusable" + W + "QEAA_NM@Z", "bool", of("weapon", ("f", 0.0)), [{}, EMPTY, dict(weapon=[f32(0x80, 100.2)])])

# --- when it is ready again
CASES.append({"name": "?IsReadyToUse" + E + "IEAA_NM@Z", "ret": "bool", "fakes": FAKES, "inputs": [
    scene(lambda s, v=v: [s.weapon, ("f", v)], weapon=[f32(0x80, until)], now=now, frame=1 / fps, slow=slow)
    for fps in (30, 60, 144, 500) for now in (0.0, 100.0, 18000.123) for v in (0.0, 0.05) for slow in (1.0, 0.25)
    for until in (now - 1, now, now + 0.4 / fps, now + 0.5 / fps, now + 0.6 / fps, now + 0.05, now + 0.05 + 0.5 / fps, now + 1)]})
case("?UpdateBusyTime" + E + "QEAAXXZ", "void", of("weapon"), [dict(now=n, GetBusyDuration=d) for n in (0.0, 3.3, 7200.017) for d in (0.0, 0.0769, 1.0)])
case("?GetBusyDuration" + E + "MEAAMXZ", "float", of("weapon"), [dict(GetUseRate=r) for r in (600.0, 780.0, 857.0, 1.0)])
case("?GetUseRate" + E + "UEAAMXZ", "float", of("weapon"), [{}])
case("?GetWielder" + E + "QEBAPEAVCPawn@@XZ", "ptr", of("weapon"), [{}, dict(wielded=0)])
CASES.append({"name": "?GetBonusWithWielder" + E + "QEBAMW4EBonusAttribute@@M_N@Z", "ret": "float", "fakes": FAKES, "inputs": [
    scene(lambda s, k=k, v=v, f=f: [s.weapon, k, ("f", v), f], wielded=x) for k, v, f, x in ((1, 2.0, 0, 1), (0x13, -1.5, 1, 1), (5, 0.5, 1, 0))]})
CASES.append({"name": "?GetBonusWithWielder" + E + "QEBAMPEAVCPawn@@W4EBonusAttribute@@M_N@Z", "ret": "float", "fakes": FAKES, "inputs": [
    scene(lambda s, k=k, v=v, f=f, x=x: [s.weapon, s.pawn if x else 0, k, ("f", v), f]) for k, v, f, x in ((1, 2.0, 0, 1), (0x13, -1.5, 1, 1), (5, 0.5, 1, 0))]})
case("?GetBusyDuration" + W + "MEAAMXZ", "float", of("weapon"), [{}, dict(props=[f32(0x7C, 1.5)]), dict(props=[f32(0x7C, 1.5)], wielded=0),
                                                               dict(GetUseRate=90.0)])
case("?GetUseRate" + W + "UEAAMXZ", "float", of("weapon"), [{}, dict(impl=[f32(0x80, 90.0)]), dict(impl=[f32(0x80, 0.0)]), dict(props=[f32(0x74, 780.0)])])
case("?SetUseRateOverride" + W + "QEAAXM@Z", "void", of("weapon", ("f", 450.0)), [{}])

# --- ammunition
AMMO = [dict(impl=[i32(0x104, n)]) for n in (0, 1, 3, 30)]
for name, who in ((I, "impl"), (W, "weapon")):
    CASES.append({"name": "?WithdrawClipAmmo" + name + "QEAAHH@Z", "ret": "u32", "fakes": FAKES, "inputs": [
        scene(lambda s, n=n, who=who: [getattr(s, who), n], **h) for h in AMMO for n in (-1, 0, 1, 2, 3, 31)]})
CASES.append({"name": "?SetAmmoInClip" + W + "QEAAXH@Z", "ret": "void", "fakes": FAKES, "inputs": [
    scene(lambda s, n=n: [s.weapon, n], **h) for h in AMMO for n in (0, 1, 30)]})
case("?ComputeSelfDamagePerShot" + I + "QEAAMPEAVCPawn@@@Z", "float", with_pawn("impl"), [
    dict(ClipSize=c, props=[i32(0x210, k)]) for c in (-1, 0, 1, 30) for k in (0, 1, 380, -1)])
case("?IsReloadRequired" + W + "QEAA_NXZ", "bool", of("weapon"), [EMPTY | dict(HasAmmo=1), EMPTY, dict(HasAmmo=1), EMPTY | dict(HasAmmo=1, ClipSize=0)])

# --- plain questions
STATE = [dict(impl=[f32(o, rng.uniform(0, 5)) for o in range(0x250, 0x274, 4)] + [i32(0x108, k), i32(0xF8, k - 1), i32(0x104, 7 * k), byte(0x450, k & 1)])
         for k in range(3)]
for name, ret in (("?IsEquipped%sQEAA_NXZ", "bool"), ("?IsJammed%sQEBA_NXZ", "bool"), ("?GetAmmoInClip%sQEBAHXZ", "u32"), ("?GetConsecutiveShots%sQEBAHXZ", "u32"),
                  ("?ResetConsecutiveShots%sQEAAXXZ", "void"), ("?GetCurrentBaseSpread%sQEAAMXZ", "float"), ("?GetCurrentBulletSpread%sQEBAMXZ", "float"),
                  ("?GetCurrentBulletSpreadForReticuleDisplay%sQEBAMXZ", "float"), ("?GetMaxBulletSpread%sQEBAMXZ", "float"),
                  ("?GetMovementSpread%sQEBAMXZ", "float"), ("?GetTimeSinceLastShot%sQEBAMXZ", "float"), ("?GetIronsightFOV%sQEBAAEAVCPawnFOV@@XZ", "ptr"),
                  ("?GetIronsightNearFOV%sQEBAAEAVCPawnFOV@@XZ", "ptr"), ("?GetRecoil%sQEAAAEAV?$CInterpolatingData@VCRecoilInfo@@@@XZ", "ptr")):
    case(name % W, ret, of("weapon"), STATE, **({"fakes": {k: v for k, v in FAKES.items()}}))
MODES = [dict(mode=m, impl=[byte(0x24D, p)]) for m in (0, 1, 2) for p in (0, 1)]
case("?IsSingleShot" + W + "QEBA_NXZ", "bool", of("weapon"), MODES)
case("?NeedsPrepare" + W + "QEBA_NXZ", "bool", of("weapon"), MODES)
case("?SetWeaponPrepared" + W + "QEAAXXZ", "void", of("weapon"), MODES)
case("?GetBurstLength" + W + "QEBAHXZ", "u32", of("weapon"), [dict(GetBurstLength=3), {}])
case("?GetUseSignal" + W + "UEAAAEBVCStringID@@PEAVCPawn@@@Z", "ptr", with_pawn("weapon"), [{}])
case("?GetNoUseWhenRunningSignal" + W + "UEAAAEBVCStringID@@PEAVCPawn@@@Z", "ptr", with_pawn("weapon"), [{}])
case("?Use" + W + "UEAAXPEAVCPawn@@@Z", "void", with_pawn("weapon"), [{}])
case("?PrepareToUse" + W + "QEAAXPEAVCPawn@@@Z", "void", with_pawn("weapon"), [{}])
case("?PreStopUse" + W + "QEAAXPEAVCPawn@@@Z", "void", with_pawn("weapon"), [{}])
case("?StopUse" + W + "UEAAXPEAVCPawn@@@Z", "void", with_pawn("weapon"), [{}])
CASES.append({"name": "?Update" + W + "UEAAXMW4EEntityUpdateFlags@@@Z", "ret": "void", "fakes": FAKES, "inputs": [
    scene(lambda s, d=d: [s.weapon, ("f", d), 1], **h) for d in (0.016, 0.1) for h in (
        {}, dict(impl=[byte(0x450, 1), f32(0x54, 3.0)], weapon=[f32(0x98, 5.0)]), dict(impl=[byte(0x450, 1)], IsAI=1), dict(impl=[byte(0x450, 1)], InProgress=0),
        dict(impl=[byte(0x450, 1)], wielded=0))]})
CASES.append({"name": "?GetModifiedRecoilValues" + W + "QEBAXAEAM00@Z", "ret": "void", "fakes": FAKES, "inputs": [
    scene(lambda s: [s.weapon, pack(1), pack(2), pack(3)], props=[(0xE4, pack(0.2, 0.3)), f32(0x1B0, 0.25), f32(0x384, 0.6)], ads=a, wielded=x, attachments=t)
    for a, x in ((0, 1), (1, 1), (1, 0)) for t in (
        (), ((2, 1, (0.5, 0.1, 2.0)),), ((2, 1, (0.5, -0.1, 2.0)), (2, 0, (3.0, 3.0, 3.0)), (0, 1, (9, 9, 9)), (1, 1, (9, 9, 9)), (2, 1, (1.5, 0.3, 0.7))),
        ((2, 1, (-1.0, -5.0, -2.0)),))]})
