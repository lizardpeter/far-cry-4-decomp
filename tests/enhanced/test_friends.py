"""P0156, P0157: the players of the server in fc4_online.ini as the game's friends, and invitations through that server.

Without a server the two Uplay calls go to Uplay's loader, or with P0005 to nobody, and the others to the original."""
import struct

from session import Session
from test_online import IMPORTS, SERVER, text, using, wide

LIST, EVENT = "UPLAY_FRIENDS_GetFriendList", "UPLAY_GetNextEvent"
NOTIFY = "?ProcessNotificationEvent_V1@GlobalNotificationEventManager@rdv@@UEAAXIIAEBVNotificationEvent@2@@Z"
INVITE = "?SendInvite@CGameInviteProvider_UPlayPC@@UEAA?AW4SessionResult@@PEAVCSendInviteParam@@AEAVCServiceCallContext@@@Z"
SHOW = "?ShowSystemUIForInvites@CGameInviteProvider_UPlayPC@@UEAAXXZ"
READY = "?IsReadyForFriendUpdates@CSessionManager@@QEAA_NXZ"
LIST_CHANGED, FRIEND_CHANGED = 10000, 10001
ACCEPT, DECLINE = 9, 10
UPLAY = 0x5550000
world = {}  # what the fakes of a check answer


def module(r):
    name = text(wide(r, 0))
    return UPLAY if name == "uplay_r1_loader64.dll" else 0x180000000


def put(r, data):
    p = r.alloc(len(data))
    r.write(p, data)
    return p


def uuid_text(r):
    raw = r.m.read(r.arg(0), 16)
    r.write(r.arg(1), struct.pack("<Q", put(r, raw.hex().encode() + b"\0")))
    return r.arg(1)


def widen(r):
    r.write(r.arg(0), struct.pack("<Q", put(r, struct.pack("<i", 2) + bytes(4) + r.m.cstr(r.arg(1)) + b"\0")))


def wide_text(r, va):
    return r.m.cstr(r.m.u64(va) + 8).decode()


def box(r):
    object_, function = struct.unpack("<QQ", r.m.read(r.arg(3), 16))
    r.m.calls.append(("box", wide_text(r, r.arg(1)), wide_text(r, r.arg(2)), r.arg(4) & 0xFFFFFFFF))
    world["answer"] = object_, function
    return r.arg(0)


def push(r):
    r.write(r.arg(1), struct.pack("<I", 77))
    return r.arg(1)


def make_id(r):
    r.write(r.arg(0), struct.pack("<QQ", put(r, r.m.read(r.arg(1), r.arg(2) & 0xFFFFFFFF) + b"\0"), 0))
    return r.arg(0)


def log(name, read, result=0):
    def fake(r):
        r.m.calls.append((name, *read(r)))
        return result
    return fake


FAKES = {
    "?GetStringValue@qUUID@rdv@@QEBA?AVString@2@XZ": uuid_text, "??1String@rdv@@QEAA@XZ": lambda r: 0,
    READY: lambda r: world["ready"],
    "?Char2Wide@ndStringUtils@@YAXAEAV?$ndStringBase@G@@PEBD@Z": widen, "?FrameFree@CMemMng@@SAXPEAX@Z": lambda r: 0,
    "??0CPlayerPlatformIdWrapper@@QEAA@PEBEK@Z": make_id, "??1CPlayerPlatformIdWrapper@@QEAA@XZ": lambda r: 0,
    "?GetCachedInviteFromUser@CFCXFriendService@@QEAAPEBUSInviteInfo@CFriendService@@AEBVCPlayerPlatformIdWrapper@@"
    "W4EType@23@@Z": lambda r: world["cached"],
    "?HandleGameInviteAction@CFCXFriendService@@QEAAXPEAVCFireUiPlayer@@W4EContextMenuAction@1@"
    "AEBVCPlayerPlatformIdWrapper@@@Z": log("action", lambda r: (r.arg(2) & 0xFFFFFFFF, r.m.cstr(r.m.u64(r.arg(3))).decode())),
    "??0CFireGameMessageBoxParam@@QEAA@AEBV?$ndStringBase@G@@0AEBV?$CSimpleCallback2@X$$CBVCStringID@@"
    "W4E_MessageBoxResult@@@@W4EButtonType@CGameMessageBoxParam@@@Z": box,
    "??1CFireGameMessageBoxParam@@UEAA@XZ": lambda r: 0,
    "?SetButtonCaption@CGameMessageBoxParam@@QEAAXW4EButtonType@1@AEBV?$ndStringBase@G@@@Z":
        log("caption", lambda r: (r.arg(1) & 0xFFFFFFFF, wide_text(r, r.arg(2)))),
    "?Push@CGameMessageBoxManager@@QEAA?AVCStringID@@AEBVCGameMessageBoxParam@@@Z": push,
    "?Pop@CGameMessageBoxManager@@QEAAXAEBVCStringID@@@Z": log("pop", lambda r: (struct.unpack("<I", r.m.read(r.arg(1), 4))[0],)),
    "?CancelJoinSession@CFCXCoopService@@QEAAX_N@Z": log("cancel", lambda r: (r.arg(1) & 0xFF,)),
    "?OpenSession@CFCXCoopService@@QEAA_N_N0@Z": log("open", lambda r: (r.arg(1) & 0xFF, r.arg(2) & 0xFF), 1),
    "?SendInvite@CGameInviteProvider_RdV@@EEAA?AW4SessionResult@@PEAVCSendInviteParam@@AEAVCServiceCallContext@@@Z":
        log("by server", lambda r: tuple(r.arg(i) for i in range(3)), 5),
}
NEEDS = IMPORTS | {"GetModuleHandleW": module, "GetProcAddress": lambda r: 0}


class Game:
    """The two sides of the game that matter here: the library, which gets notifications, and each frame's events."""

    def __init__(self, s):
        self.s = s
        for name in ("?ms_instance@CSessionManager@@1PEAV1@EA", "?ms_instance@CGameMessageBoxManager@@1PEAV1@EA",
                     "?ms_currentGameModeInstance@CFCXFriendService@@0PEAV1@EA"):
            s.w.u64(s.w.va(name), s.w.alloc(bytes(0x300)))
        for name in ("CFCXCoopService", "CFCXPauseServiceMP"):
            self.mode(name, False)
        world.update(ready=1, cached=0x1234)
        tree = s.w.alloc(bytes(0x40))
        s.w.u64(tree, tree)  # no managers: what the original gets, it passes to nobody
        self.manager = s.w.alloc(bytes(0xA8) + struct.pack("<Q", tree) + bytes(16))

    def mode(self, name, is_on):
        self.s.w.u64(self.s.w.va(f"?ms_currentGameModeInstance@{name}@@0PEAV1@EA"), self.s.w.alloc(bytes(0x200)) if is_on else 0)

    def says(self, player, words):
        event = self.s.w.alloc(bytes(8) + bytes([player]) * 16 + struct.pack("<Q", self.s.w.alloc(words.encode() + b"\0")))
        self.s.run(NOTIFY, [self.manager, 6, 0, event])

    def friend(self, va):
        id_, name, relationship, presence = struct.unpack("<QQi4xQ", self.s.m.read(va, 32))
        state, flags, session = struct.unpack("<i12xQQ", self.s.m.read(presence, 32))
        return (self.s.m.cstr(id_).decode()[:2], self.s.m.cstr(name).decode(), relationship, state <= 1,
                self.s.m.u64(session) if session else 0)

    def frame(self):
        event = self.s.w.alloc(bytes(0x40))
        if not self.s.run(EVENT, [event], "bool"):
            return None
        kind, data = struct.unpack("<i4xQ", self.s.m.read(event, 16))
        return (kind, *(self.friend(self.s.m.u64(data + at)) for at in (0, 8))) if kind == FRIEND_CHANGED else (kind,)

    def list(self, most=255):
        out = self.s.w.alloc(b"\xff" * 16)
        assert self.s.run(LIST, [most, out], "u32") == 1
        count, entries = struct.unpack("<I4xQ", self.s.m.read(out, 16))
        return [self.friend(self.s.m.u64(entries + 8 * i)) for i in range(count)]


def friends(call):
    with using(SERVER), Session(call) as s:
        g = Game(s)
        assert g.list() == [] and g.frame() is None
        g.says(0xAA, "nobody")
        g.says(0xBB, "friend 0 Amita")
        world["ready"] = 0
        assert g.frame() is None, "the game would pass over it"
        world["ready"] = 1
        assert g.frame() == (LIST_CHANGED,)
        assert g.frame() == (FRIEND_CHANGED, ("bb", "Amita", 0, True, 0), ("bb", "Amita", 1, True, 0)), "a new friend"
        assert g.frame() is None
        g.says(0xBB, "friend 41 Amita")
        assert g.frame() == (FRIEND_CHANGED, ("bb", "Amita", 1, True, 0), ("bb", "Amita", 1, True, 41)), "in a match"
        g.says(0xCC, "friend 7 Sabal")
        assert [g.frame() and g.frame()[0], g.frame()] == [FRIEND_CHANGED, None]
        assert g.list() == [("bb", "Amita", 1, True, 41), ("cc", "Sabal", 1, True, 7)] and len(g.list(1)) == 1
        g.says(0xBB, "gone")
        assert g.frame() == (FRIEND_CHANGED, ("bb", "Amita", 1, True, 41), ("bb", "Amita", 1, False, 0))
        g.says(0xBB, "friend 0 Amita")
        assert g.frame()[2] == ("bb", "Amita", 1, True, 0), "back again"
        g.says(0xAA, "nobody")
        assert [g.frame()[2][3], g.frame()[2][3], g.frame()] == [False, False, None], "logged in anew: the old ones are gone"
        for player in range(1, 255):
            g.says(player, f"friend 0 Player{player}")
        for player in range(1, 5):  # more than there is room for
            g.says(player, "friend 0 " + "x" * 200)
        assert 254 <= len(g.list()) <= 255
        for nonsense in ("friend", "friend x", "", "gone ", '{"facility":"RendezVous"}'):
            g.says(0xDD, nonsense)
        assert "dd" not in [f[0] for f in g.list()][-1:] or g.list()[-1][1].startswith("Player")


INVITATION = '{"facility":"GameSession","code":3,"params":{"minortype":5,"param2":41,"param3":1,"string":""}}'


def invitations(call):
    with using(SERVER), Session(call) as s:
        g = Game(s)

        def asked():
            g.frame()
            return [c for c in s.m.calls if c[0] == "box"]

        g.says(0xBB, "friend 41 Amita")
        g.frame(), g.frame()
        assert not asked()
        g.mode("CFCXPauseServiceMP", True)
        g.says(0xBB, INVITATION)
        assert not asked(), "not over a match"
        g.mode("CFCXPauseServiceMP", False)
        world["cached"] = 0
        assert not asked(), "the game hasn't got the session yet"
        world["cached"] = 0x1234
        assert asked() == [("box", "INVITATION", "Amita invites you to their game.", 0x11)]
        assert [c for c in s.m.calls if c[0] == "caption"] == [("caption", 1, "Accept"), ("caption", 0x10, "Decline")]
        assert not asked(), "once"
        object_, function = world["answer"]
        for result, action in ((0, ACCEPT), (1, DECLINE)):
            s.m.calls = []
            s.m.call(function, [object_, s.w.alloc(struct.pack("<I", 77)), result], "void")
            assert s.m.calls == [("pop", 77), ("action", action, "bb" * 16)], f"{s.m.calls}"
            g.says(0xBB, INVITATION)
            assert asked()
        s.m.call(function, [object_, s.w.alloc(struct.pack("<I", 77)), 1], "void")
        g.mode("CFCXCoopService", True)
        g.says(0xBB, INVITATION)
        assert not asked(), "not over the campaign"
        s.run(SHOW, [0])
        assert [c[0] for c in s.m.calls].count("box") == 1, "but when the player asks"
        s.m.call(function, [object_, s.w.alloc(struct.pack("<I", 77)), 1], "void")
        s.run("?InviteFriend@@YA_NPEBD@Z", [s.w.alloc(b"Amita\0")], "bool")
        assert s.m.calls == [("action", 7, "bb" * 16), ("cancel", 1), ("open", 1, 1)], f"{s.m.calls}"
        assert not s.run("?InviteFriend@@YA_NPEBD@Z", [s.w.alloc(b"Nobody\0")], "bool") and not s.m.calls
        g.mode("CFCXCoopService", False)
        g.says(0xBB, INVITATION)
        g.says(0xBB, "friend 0 Amita")
        g.frame()
        assert not asked(), "whoever invited has left"


def without(call):
    """Nobody without a server and Uplay; the notifications are the original's."""
    with using({("patches", "P0005"): "1"}), Session(call) as s:
        g = Game(s)
        g.says(0xBB, "friend 0 Amita")
        assert g.frame() is None and g.list() == []


def sends(call):
    args = [0x1111, 0x2222, 0x3333]
    with using(SERVER):
        assert call(args) == 5 and call.observed == [("by server", *args)]


def overlay(call):
    with using({}):
        call([0])
        assert call.observed == [("overlay", 5)], f"{call.observed}"
    with using(SERVER):
        call([0])
        assert call.observed == []


CASES = [
    {"name": EVENT, "ret": "bool", "check": friends, "fakes": FAKES, "imports": NEEDS},
    {"name": LIST, "ret": "u32", "check": without, "fakes": FAKES, "imports": NEEDS},
    {"name": NOTIFY, "ret": "void", "check": invitations, "fakes": FAKES, "imports": NEEDS},
    {"name": INVITE, "ret": "u32", "check": sends, "fakes": FAKES, "imports": NEEDS},
    {"name": SHOW, "ret": "void", "check": overlay, "fakes": FAKES | {"UPLAY_OVERLAY_Show": log("overlay", lambda r: (r.arg(0),))},
     "imports": NEEDS},
]
