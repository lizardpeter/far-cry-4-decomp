"""P0176: the return to the title screen ends the login, and the title screen doesn't take a press while a logout is under way."""
import struct

from session import Session

RETURN = "?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ"
PRESS = "?Execute@CTitleScreenInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z"
CREDENTIALS = "?GetCredentials@CFCXLoginService@@QEBAPEBUSLoginStateMachine@NS_LoginService@@E@Z"
SET = "?SetLoginStatusInternal@CFCXLoginService@@QEAAXEW4ELoginStatus@NS_LoginService@@@Z"
SERVICE, MANAGER = "?ms_currentGameModeInstance@CFCXLoginService@@0PEAV1@EA", "?ms_instance@IGameModeManager@@1PEAV1@EA"
NONE = 255


def login(w, status, after=0):
    """the login service with one player, whose login has this status"""
    state = w.alloc(b"\x05" * 0x2C + struct.pack("<i", status) + b"\x05" * 0x38 + struct.pack("<i", after) + b"\x05" * 0x14)
    return w.alloc(bytes(0x1B0) + bytes([0 if status else NONE]) + bytes(0x4F)), state


def find(states):
    return lambda r: states.get((r.arg(0), r.arg(1) & 0xFF), 0)


def returned(call):
    # the status and what is planned for after a logout; then the status asked for, and whether that plan is dropped
    for status, after, asked, dropped in ((11, 0, 12, True), (3, 0, 12, True), (4, 1, 12, True), (12, 1, None, True), (13, 1, None, True),
                                          (13, 2, None, True), (14, 1, None, False), (15, 1, None, False), (0, 1, None, False)):
        with Session(call) as s:
            m, w = s.m, s.w
            service, state = login(w, status, after)
            order = []
            m.use({m.u64(m.recon.exports["__imp_original$" + RETURN]): lambda r: order.append("title") or 0,
                   CREDENTIALS: find({(service, 0): state}),
                   SET: lambda r: order.append((r.arg(0), r.arg(1) & 0xFF, r.arg(2) & 0xFFFFFFFF)) or 0}, None, {})
            before = m.read(state, 0x80)
            s.run(RETURN, [service])
            assert order == ["title"] + ([(service, 0, asked)] if asked else []), (status, order)
            now = m.read(state, 0x80)
            assert now == before[:0x68] + (bytes(4) if dropped else before[0x68:0x6C]) + before[0x6C:], status


def pressed(call):
    # the status of the login; whether there is a game mode; whether the original takes the press
    for status, mode, taken in ((0, 1, True), (3, 1, True), (11, 1, True), (12, 1, False), (13, 1, False), (14, 1, True), (13, 0, True)):
        with Session(call) as s:
            m, w = s.m, s.w
            service, state = login(w, status)
            manager = w.alloc(bytes(0xB0) + bytes([mode]) + bytes(15))
            w.u64(w.va(SERVICE), service)
            w.u64(w.va(MANAGER), manager)
            calls = []
            m.use({m.u64(m.recon.exports["__imp_original$" + PRESS]): lambda r: calls.append([r.arg(i) for i in range(3)]) or 0,
                   CREDENTIALS: find({(service, 0): state})}, None, {})
            s.run(PRESS, [0x4000, 0x5000, 0x6000])
            assert calls == ([[0x4000, 0x5000, 0x6000]] if taken else []), (status, mode)
            for empty in (SERVICE, MANAGER):  # before there is a login service or a game mode at all
                w.u64(w.va(empty), 0)
                calls.clear()
                s.run(PRESS, [0x4000, 0x5000, 0x6000])
                assert len(calls) == 1


CASES = [{"name": RETURN, "ret": "void", "check": returned}, {"name": PRESS, "ret": "void", "check": pressed}]
