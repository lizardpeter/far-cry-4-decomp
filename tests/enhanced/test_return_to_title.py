"""P0176: the return to the title screen ends the login and drops the messages about what was left, no main menu opens over it, and it
doesn't take a press while a logout is under way. P0177: that press asks for the server, however the menu was loaded."""
import struct

from session import Session

RETURN = "?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ"
PRESS = "?Execute@CTitleScreenInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z"
CREDENTIALS = "?GetCredentials@CFCXLoginService@@QEBAPEBUSLoginStateMachine@NS_LoginService@@E@Z"
SET = "?SetLoginStatusInternal@CFCXLoginService@@QEAAXEW4ELoginStatus@NS_LoginService@@@Z"
SERVICE, MANAGER = "?ms_currentGameModeInstance@CFCXLoginService@@0PEAV1@EA", "?ms_instance@IGameModeManager@@1PEAV1@EA"
ROOT, PURGE = "?ReturnToMainMenuRoot@CFCXLoginService@@QEAAXXZ", "?PurgeAll@CFCXFrontEndUiEngine@NS_FrontEndUi@@AEAAXW4EUiPriority@2@_N@Z"
UI = "?ms_instance@CFCXFrontEndUiEngine@NS_FrontEndUi@@1PEAV12@EA"
START, NET = "?HandlePressStartInternal@CAccountHandler@@AEAAXEE@Z", "?ms_instance@CNetGameControllerManager@@1PEAV1@EA"
ONLINE = "?Online@@YAPEBUOnlineSettings@@XZ"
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
            w.u64(w.va(UI), 0x7000 if status != 4 else 0)
            m.use({PURGE: lambda r: order.append(("messages", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2) & 0xFF)) or 0,
                   m.u64(m.recon.exports["__imp_original$" + RETURN]): lambda r: order.append("title") or 0,
                   CREDENTIALS: find({(service, 0): state}),
                   SET: lambda r: order.append((r.arg(0), r.arg(1) & 0xFF, r.arg(2) & 0xFFFFFFFF)) or 0}, None, {})
            before = m.read(state, 0x80)
            s.run(RETURN, [service])
            purged = [("messages", 0x7000, 0x7FFFFFFF, 1)] if status != 4 else []  # 4: before there is a queue
            assert order == ["title"] + purged + ([(service, 0, asked)] if asked else []), (status, order)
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


def to_menu(call):
    for front_end, opens in ((-1, False), (0, True), (0xE, True)):
        with Session(call) as s:
            m, w = s.m, s.w
            calls = []
            m.use({m.u64(m.recon.exports["__imp_original$" + ROOT]): lambda r: calls.append(r.arg(0)) or 0}, None, {})
            service = w.alloc(bytes(0x1E4) + struct.pack("<i", front_end) + bytes(16))
            s.run(ROOT, [service])
            assert calls == ([service] if opens else []), front_end


def started(call):
    # is there a server in the settings; how the menu was loaded; what the original sees
    for online, offline, seen in ((1, 1, 0), (1, 0, 0), (0, 1, 1), (0, 0, 0)):
        with Session(call) as s:
            m, w = s.m, s.w
            net = w.alloc(b"\x05" * 0x60 + bytes([offline]) + b"\x05" * 15)
            w.u64(w.va(NET), net)
            calls = []
            m.use({m.recon.exports[ONLINE]: lambda r: 0x9000 * online,
                   m.u64(m.recon.exports["__imp_original$" + START]):
                       lambda r: calls.append((r.arg(0), r.arg(1) & 0xFF, r.arg(2) & 0xFF, m.read(net + 0x60, 1)[0])) or 0}, None, {})
            s.run(START, [0x4000, 0, 2])
            assert calls == [(0x4000, 0, 2, seen)], (online, offline)
            assert m.read(net, 0x70) == b"\x05" * 0x60 + bytes([offline]) + b"\x05" * 15, "as it was"


CASES = [{"name": RETURN, "ret": "void", "check": returned}, {"name": ROOT, "ret": "void", "check": to_menu},
         {"name": START, "ret": "void", "check": started}, {"name": PRESS, "ret": "void", "check": pressed}]
