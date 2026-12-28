"""P0090 to P0095: the login, the playlists and the way to the other players, with and without a server in fc4_online.ini.

Without one (no file, or no address, or something in it that can't be used) every function behaves as the original.
tests/online plays the whole of it, with the original client and the server's process."""
import struct

SERVER = {("server", "address"): "192.0.2.7", ("server", "port"): "21007", ("server", "access_key"): "some-key", ("server", "key"): "0123456789abcdefABCDEF" + "5" * 42,
          ("player", "name"): "Ajay", ("player", "password"): "correct horse"}
UNCHECKED = [SERVER | {("patches", p): "1"} for p in ("P0003", "P0004", "P0005")]  # no Uplay or Steam: no online play
UNUSABLE = [{}, *UNCHECKED, {("player", "name"): "Ajay"}, SERVER | {("server", "port"): "0"}, SERVER | {("server", "port"): "65536"},
            SERVER | {("server", "address"): "x" * 200}, SERVER | {("player", "name"): ""}, SERVER | {("player", "name"): "Ajay\u00e9"},
            SERVER | {("player", "password"): "x" * 129}, SERVER | {("server", "access_key"): "x" * 64},
            *(SERVER | {("server", "key"): k} for k in ("", "5" * 63, "5" * 65, "5" * 66, "g" + "5" * 63, "5" * 31 + " " + "5" * 32))]
ini = {}  # what the file has


class using:
    def __init__(self, settings):
        self.settings = settings

    def __enter__(self):
        ini.clear()
        ini.update(self.settings)

    def __exit__(self, *_):
        ini.clear()


def wide(r, i):
    return r.m.wstr(r.arg(i)) if r.arg(i) else ""


def text(value):
    return value if isinstance(value, str) else bytes(value).decode("utf-16-le")


def ini_file(r, i):
    assert text(wide(r, i)) == "C:\\Game\\Saved\\fc4_online.ini", f"reads {wide(r, i)!r}"


def ini_string(r):
    ini_file(r, 5)
    value = ini.get((text(wide(r, 0)), text(wide(r, 1))), text(wide(r, 2)))[:(r.arg(4) & 0xFFFFFFFF) - 1]
    r.write(r.arg(3), (value + "\0").encode("utf-16-le"))
    return len(value)


def ini_int(r):
    if text(wide(r, 0)) == "patches":  # fc4_enhanced.ini
        return int(ini.get(("patches", text(wide(r, 1))), 0))
    ini_file(r, 3)
    return int(ini.get((text(wide(r, 0)), text(wide(r, 1))), r.arg(2) & 0xFFFFFFFF))


def module_name(r):
    r.write(r.arg(1), "C:\\Game\\bin\\FC64.dll\0".encode("utf-16-le"))
    return len("C:\\Game\\bin\\FC64.dll")


IMPORTS = {"GetModuleHandleW": lambda r: 0x180000000, "GetModuleFileNameW": module_name, "WriteFile": lambda r: 1,
           "GetPrivateProfileStringW": ini_string, "GetPrivateProfileIntW": ini_int}


def rdv_string(r, va):  # an rdv::String is a pointer to its text
    return r.m.cstr(r.m.u64(va)).decode()


def make_string(r):
    p = r.alloc(len(r.m.cstr(r.arg(1))) + 1)
    r.write(p, r.m.cstr(r.arg(1)) + b"\0")
    r.write(r.arg(0), struct.pack("<Q", p))
    return r.arg(0)


def log(name, read, result=1):
    def fake(r):
        r.m.calls.append((name, *read(r)))
        return result
    return fake


STRINGS = {"??0String@rdv@@QEAA@PEBD@Z": make_string, "??1String@rdv@@QEAA@XZ": lambda r: 0}


def off(items, changed):
    """With settings that can't be used, the replacement does what the original does; with a server, `changed` holds.
    (Not `same`, which would also compare the replacement's own memory of having read the file.)"""
    def check(call):
        for item, settings in ((i, s) for i in items for s in UNUSABLE):
            with using(settings):
                expected = call(item, original=True), call.heap, call.observed
                assert (call(item), call.heap, call.observed) == expected, f"with {settings}: {call.observed}, not {expected[2]}"
        with using(SERVER):
            changed(call)
    return check


# --- P0090: the web services' provider is asked first, or RendezVous'
WEB = "?DoLogin@COnlineServicesLoginOperationProvider_US@@UEAA_NV?$CSmartPtr@VCClient@@@@KE@Z"
RDV = "?DoLogin@COnlineServicesLoginOperationProvider_RdV@@UEAA_NV?$CSmartPtr@VCClient@@@@KE@Z"
place = {}


def provider(name, error):
    def fake(r):
        client = r.m.u64(r.arg(1))
        r.write(client + 8, struct.pack("<I", struct.unpack("<I", r.read(client + 8, 4))[0] - 1))
        r.write(r.arg(0) + 0x18, struct.pack("<I", error))
        r.m.calls.append((name, r.arg(2) & 0xFFFFFFFF, r.arg(3) & 0xFF))
        return place["finished"]
    return fake


def online_login(finished):
    def setup(w):
        place["finished"] = finished
        web, rdv = (w.alloc(struct.pack("<Q", w.alloc(bytes(0x20) + struct.pack("<Q", w.va(n)))) + bytes(0x18)) for n in (WEB, RDV))
        client = w.alloc(struct.pack("<QI", 0, 5) + bytes(16))
        this = w.alloc(bytes(0x18) + b"\xEE" * 4 + bytes(0x1C) + struct.pack("<QQ", web, rdv))
        place.update(this=this, web=web, rdv=rdv)
        return [this, w.alloc(struct.pack("<Q", client)), 0x3FFF, 2]
    return setup


def online_changed(call):
    from harness import HEAP
    for finished in (0, 1):
        assert call(online_login(finished)) == finished
        assert call.observed == [("rdv", 0x3FFF, 2)], f"asked {call.observed}"
        at = place["this"] - HEAP
        assert call.heap[at + 0x38:at + 0x40] != call.heap[at + 0x40:at + 0x48], "both providers must be in their places again"
        error = struct.unpack_from("<I", call.heap, at + 0x18)[0]
        assert error == (0x222 if finished else 0xEEEEEEEE), f"the operation's result is {error:X}"
        call(online_login(finished), original=True)
        assert call.observed == [("web", 0x3FFF, 2)]


ONLINE = {"name": "?DoLogin@COnlineServicesLoginOperationProvider_Online@@UEAA_NV?$CSmartPtr@VCClient@@@@KE@Z", "ret": "bool",
          "fakes": {WEB: provider("web", 0x111), RDV: provider("rdv", 0x222)}, "check": off([online_login(0), online_login(1)], online_changed)}


# --- P0091
def param(w):
    place["param"] = w.alloc(struct.pack("<QQI", 0, 0, 3) + bytes(0x40))
    return w.alloc(struct.pack("<Q", place["param"]))


def prepare_data(services, again=False):
    return lambda w: [w.alloc(bytes(0x28) + struct.pack("<Q", 0x5555 if again else 0) + bytes(0x20)), param(w), services]


def prepare_changed(call):
    call(prepare_data(0x7777))
    assert call.observed == [("facade", 0)], f"the library's facade gets {call.observed}"
    call(prepare_data(0x7777), original=True)
    assert call.observed == [("facade", 0x7777)]


PREPARE = {"name": "?PrepareData@CRendezVousClientImpl@@MEAAXV?$CSmartPtr@VCLoginOperationParam@@@@PEAVFacade@ubiservices@@@Z",
           "ret": "void", "fakes": {"??2RootObject@rdv@@SAPEAX_KPEBDI@Z": lambda r: r.alloc(0x58),
                                    "??0Facade@rdv@@QEAA@PEAV0ubiservices@@@Z": lambda r: r.m.calls.append(("facade", r.arg(1))) or r.arg(0),
                                    "?Reset@Facade@rdv@@QEAAXXZ": log("reset", lambda r: ())},
           "check": off([prepare_data(0), prepare_data(0x7777), prepare_data(0x7777, True)], prepare_changed)}

SERVICES = ["Health", "Localization", "News", "OfflineGameNotifications", "Challenge", "FriendSync", "IP2Location",
            "GameSession", "SkillRating", "Rpne", "PlayerStats", "Privileges", "UserStorage"]


def clients(systems):
    return lambda w: [w.alloc(bytes(0x28) + struct.pack("<Q", 0x5555) + bytes(0x20)), systems]


def clients_changed(call):
    for systems in (0x3FFF, 3, 2, 0):
        call(clients(systems), original=True)
        expected = [c for c in call.observed if c != ("FriendSync",)]
        assert (len(expected) < len(call.observed)) == bool(systems & 2)
        call(clients(systems))
        assert call.observed == expected, f"{systems:X} makes {call.observed}"


CLIENTS = {"name": "?PrepareServiceClients@CRendezVousClientImpl@@UEAAXK@Z", "ret": "void",
           "fakes": {f"??$CreateManagedClient@V{s}Client@rdv@@@Facade@rdv@@QEAAPEAV{s}Client@1@XZ": log(s, lambda r: ())
                     for s in SERVICES},
           "check": off([clients(1 << i) for i in range(14)] + [clients(0), clients(0x3FFF)], clients_changed)}


def login(w, with_param=True):
    this = w.alloc(bytes(0x28) + struct.pack("<Q", 0x5555) + bytes(0x20))
    context = w.alloc(bytes(0x18) + struct.pack("<Q", 0x6666) + bytes(0x20))
    w.u64(0x182CEAAF0, w.alloc(bytes(0x60)))  # the online services' manager; +50 is its sandbox access key, empty here
    return [this, param(w) if with_param else w.alloc(bytes(8)), context]


def login_changed(call):
    from harness import HEAP
    assert call(login) == 1
    assert call.observed == [("key", "some-key"), ("server", 0x5555, 0x6666, "correct horse", "", "192.0.2.7", 21007, "Ajay")], \
        f"logs in with {call.observed}"
    count = place["param"] - HEAP + 0x10
    assert call.heap[count] == 2, "the parameter's reference must be given back"
    call(login, original=True)
    assert [c[0] for c in call.observed] == ["login"] and call.heap[count] == 2
    assert call(lambda w: login(w, False)) == 0 and call.observed == [], "without a parameter there is no login"


LOGIN = {"name": "?Login@CRendezVousClientImpl@@UEAA_NV?$CSmartPtr@VCLoginOperationParam@@@@AEAVCServiceCallContext_RdV@@@Z",
         "ret": "bool", "fakes": STRINGS | {
             "?SetSandboxAccessKey@BackEndServices@rdv@@SAXAEBVString@2@@Z": log("key", lambda r: (rdv_string(r, r.arg(0)),)),
             "?DoLogin@Facade@rdv@@AEAA_NPEAVCallContext@2@AEBVString@2@11GV42@@Z": log("server", lambda r: (
                 r.arg(0), r.arg(1), rdv_string(r, r.arg(2)), rdv_string(r, r.arg(3)), rdv_string(r, r.arg(4)),
                 r.arg(5) & 0xFFFF, rdv_string(r, r.arg(6)))),
             "?Login@Facade@rdv@@QEAA_NPEAVCallContext@2@AEBVString@2@11@Z": log("login", lambda r: (
                 r.arg(0), r.arg(1), *(rdv_string(r, r.arg(i)) for i in (2, 3, 4))))},
         "check": off([login, lambda w: login(w, False)], login_changed)}


# --- P0092
TOKEN = "?CallLoginWithToken@SimpleAuthenticationProtocolClient@rdv@@QEAA_NPEAVProtocolCallContext@2@AEBVString@2@1" \
        "AEBVClientVersionInfo@2@PEAVqUUID@2@PEAVRVConnectionData@2@@Z"  # stands for the virtual LoginWithToken


def job(w):
    this = w.alloc(bytes(0x440))
    client = w.alloc(struct.pack("<Q", w.alloc(bytes(0x50) + struct.pack("<Q", w.va(TOKEN)))))
    for at, value in ((0x88, client), (0x2D0, 0x1234), (0x2D8, w.alloc(b"Ajay\0")), (0x2E8, w.alloc(b"password\0")), (0x430, 0x4321)):
        w.u64(this + at, value)
    place["job"] = this
    return [this]


def job_changed(call):
    assert call(job) == 1
    this = place["job"]
    assert call.observed == [("name", this + 0x90, 0x4321, "Ajay", "password", this + 0x170, 0x1234)], f"calls {call.observed}"
    call(job, original=True)
    assert [c[0] for c in call.observed] == ["token"]


JOB = {"name": "?DoLogin@JobBackEndServicesLogin@rdv@@MEAA_NXZ", "ret": "bool", "fakes": {
    "?GetSimpleAuthenticationClient@BackEndServices@rdv@@QEBAPEAVSimpleAuthenticationClient@2@XZ": lambda r: r.arg(0),
    TOKEN: log("token", lambda r: tuple(r.arg(i) for i in range(6))),
    "?LoginRDV@SimpleAuthenticationClient@rdv@@UEAA_NPEAVProtocolCallContext@2@PEAVqResult@2@AEBVString@2@2"
    "PEAVRVConnectionData@2@PEAV52@@Z": log("name", lambda r: (
        r.arg(1), r.arg(2), rdv_string(r, r.arg(3)), rdv_string(r, r.arg(4)), r.arg(5), r.arg(6)))},
    "check": off([job], job_changed)}

# --- P0090, the end of the login: the web services' provider, and RendezVous' only if that one has no error
WEB_END = "?PostLoginInitializeOnlineSystems@COnlineServicesLoginOperationProvider_US@@UEBA?AW4SessionResult@@XZ"
RDV_END = "?PostLoginInitializeOnlineSystems@COnlineServicesLoginOperationProvider_RdV@@UEBA?AW4SessionResult@@XZ"
NO_CLIENT, FAILED = 0x1D, 0x43


def post_login(web_result, rdv_result):
    def setup(w):
        place.update(web_end=web_result, rdv_end=rdv_result)
        web, rdv = (w.alloc(struct.pack("<Q", w.alloc(bytes(0x30) + struct.pack("<Q", w.va(n))))) for n in (WEB_END, RDV_END))
        return [w.alloc(bytes(0x38) + struct.pack("<QQ", web, rdv))]
    return setup


def post_login_changed(call):
    assert call(post_login(NO_CLIENT, 0), original=True) == NO_CLIENT and call.observed == [("web",)]
    for result in (0, FAILED):
        assert call(post_login(NO_CLIENT, result)) == result and call.observed == [("rdv",)], f"asked {call.observed}"


def ended(name, key):
    def fake(r):
        r.m.calls.append((name,))
        return place[key]
    return fake


POST_LOGIN = {"name": "?PostLoginInitializeOnlineSystems@COnlineServicesLoginOperationProvider_Online@@UEBA?AW4SessionResult@@XZ",
              "ret": "u32", "fakes": {WEB_END: ended("web", "web_end"), RDV_END: ended("rdv", "rdv_end")},
              "check": off([post_login(a, b) for a in (0, NO_CLIENT) for b in (0, FAILED)], post_login_changed)}

# --- P0093: the JSON is read by the original's reader in the game only; here it is read by Python's
SERVICE = 0x7777
MODES = {"FCXManVsNature", "FCXRelicHunt", "FCXPropaganda"}


def create_mode(service):
    def setup(w):
        w.u64(w.va("?ms_currentGameModeInstance@CFCXPlaylistService@@0PEAV1@EA"), service)
        w.u64(0x182D18F78, 0)
        return [w.alloc(bytes(0x100)), w.alloc(struct.pack("<I", 0x1234))]
    return setup


def web_string(r):
    r.write(r.arg(0), struct.pack("<Q", r.arg(1)))
    return r.arg(0)


def deserialize(r):
    r.m.calls.append(("playlist", r.m.cstr(r.m.u64(r.arg(0) + 0x128)).decode()))
    return place["readable"]


def create_mode_changed(call):
    import json
    place["readable"] = 1
    call(create_mode(SERVICE))
    lists = [json.loads(c[1]) for c in call.observed if c[0] == "playlist"]
    assert {p["gameMode"] for p in lists} == MODES and len({p["id"] for p in lists}) == 3
    assert all(p["minPlayersInRound"] == 2 and len(p["maps"]) == 10 for p in lists)
    assert [c for c in call.observed if c[0] != "playlist"] == [("add", SERVICE)] * 3 + [("all added", SERVICE)]
    call(create_mode(0))
    assert call.observed == [], "a mode without the service"
    place["readable"] = 0
    call(create_mode(SERVICE))
    assert {c[0] for c in call.observed} == {"playlist"}, "what can't be read isn't added"


CREATE_MODE = {"name": "?OnCreateGameMode@CGameModeManager@@AEAAXVCStringID@@@Z", "ret": "void", "fakes": {
    "??0String@ubiservices@@QEAA@PEBD@Z": web_string, "??1String@ubiservices@@QEAA@XZ": lambda r: 0,
    "??0CPlaylist@@QEAA@XZ": lambda r: r.arg(0), "??1CPlaylist@@UEAA@XZ": lambda r: 0,
    "?DeserializeJsonToPlaylist@CPlaylistCloudDataSerializer@@QEAA_NAEAVCPlaylist@@@Z": deserialize,
    "?AddPlaylists@CPlaylistService@@AEAAXAEBVCPlaylist@@@Z": log("add", lambda r: (r.arg(0),)),
    "?NotifyAllPlaylistsAdded@CPlaylistService@@IEAAXXZ": log("all added", lambda r: (r.arg(0),))},
    "check": off([create_mode(0), create_mode(SERVICE)], create_mode_changed)}

# --- P0094
PUNCH = "?CreateAndAcquireInstance@Client@punch@storm@@SAPEAV123@PEAVCore@3@AEBUPunchClientLibCompilParams@3@@Z"


def core(w):
    place["core"] = w.alloc(bytes(8) + struct.pack("<Q", 0x5555) + bytes(0x10) + b"\xEE" * 8)
    return [place["core"]]


def punch_changed(call):
    from harness import HEAP
    at = place["core"] - HEAP + 0x20
    call(core)
    assert call.observed == [] and call.heap[at:at + 8] == bytes(8), "no punch client may be made or left"
    call(core, original=True)
    assert call.observed == [("client", 0x5555)] and call.heap[at:at + 8] == struct.pack("<Q", 0x99)


# --- P0095, P0096: the packets themselves are the business of enhanced/online/paths.cpp and tests/online/nat.py. Here: what
# goes there, and that everything else is the original's.
MAIN_INIT = ("?Init@CMainSocket@echo@storm@@QEAA?AVEResult@3@PEAVCoreImpl@3@PEAVEchoImplInitParams@23@"
             "PEAVEchoImplStartupParams@23@PEAVSocketStats@3@@Z")
SEND, RECEIVE = "?SendTo@Socket@storm@@UEAAHAEBVSendParam@12@PEADK@Z", "?ReceiveFrom@Socket@storm@@UEAAHAEAVReceiveParam@12@PEADK@Z"
SERVER_ADDRESS, NEIGHBOUR = "192.0.2.7", "10.0.0.5"
net = {"in": [], "threads": [], "clock": 1000}


def pack_address(address, port):
    return struct.pack("<H", 2) + struct.pack(">H", port) + bytes(int(b) for b in address.split(".")) + bytes(8)


def unpack_address(raw):
    return ".".join(str(b) for b in raw[4:8]), struct.unpack(">H", raw[2:4])[0]


def lookup(r):
    def new(data):
        va = r.alloc(len(data))
        r.write(va, data)
        return va
    r.write(r.arg(3), struct.pack("<Q", new(struct.pack("<4iQQQQ", 0, 2, 2, 17, 16, 0, new(pack_address(SERVER_ADDRESS, 0)), 0))))
    return 0


class Asleep(Exception):
    pass


def sleep(r):
    raise Asleep


def thread(r):
    net["threads"].append(r.arg(2))
    return 0x88


def sent(r):
    data = r.read(r.arg(1), r.arg(2) & 0xFFFFFFFF)
    r.m.calls.append(("sent", *unpack_address(r.read(r.arg(4), 16)), bytes(data)))
    return len(data)


def received(r):
    if not net["in"]:
        return 0xFFFFFFFF
    data, address = net["in"].pop(0)
    r.write(r.arg(1), data)
    r.write(r.arg(4), pack_address(*address))
    return len(data)


SOCKETS = {"getaddrinfo": lookup, "freeaddrinfo": lambda r: 0, "socket": lambda r: 0x44, "connect": lambda r: 0,
           "getsockname": lambda r: r.write(r.arg(1), pack_address("192.168.1.10", 9000)) or 0, "closesocket": lambda r: 0,
           "sendto": sent, "#20": sent, "recvfrom": received, "#17": received, "WSAGetLastError": lambda r: 10035,
           "#111": lambda r: 10035, "gethostname": lambda r: r.write(r.arg(0), b"pc\0") or 0,
           "#57": lambda r: r.write(r.arg(0), b"pc\0") or 0,
           "SystemFunction036": lambda r: r.write(r.arg(0), bytes(range(1, (r.arg(1) & 0xFF) + 1))) or 1,
           "GetTickCount64": lambda r: net["clock"], "CreateThread": thread, "CloseHandle": lambda r: 1, "Sleep": sleep,
           "AcquireSRWLockExclusive": lambda r: 0, "ReleaseSRWLockExclusive": lambda r: 0}


def own_address(w):
    return [w.alloc(bytes(0x50))]


def address_changed(call):
    from harness import HEAP
    result = call(own_address)
    first = call.heap[result - HEAP + 0x10:result - HEAP + 0x14]
    assert first[0] >= 240, f"{list(first)}: not a game address"


OWN_ADDRESS = {"name": "?GetFirstValidLocalAddress@IPAddress@storm@@SA?BV12@XZ", "ret": "u64", "more": SOCKETS,
               "check": off([own_address], address_changed)}


def ip_address(w, address, port):
    return w.alloc(struct.pack("<QI", 0, 0x97) + pack_address(address, port) + bytes(0x60))


def plain_send(to):
    def setup(w):
        w.m.calls.clear()
        return [w.alloc(bytes(8) + struct.pack("<I", 0x44) + bytes(0x80)), ip_address(w, to, 9000), w.alloc(b"hello"), 5]
    return setup


def plain_receive(packets):
    def setup(w):
        net["in"] = list(packets)
        return [w.alloc(bytes(8) + struct.pack("<I", 0x44) + bytes(0x80)), ip_address(w, "0.0.0.0", 0), w.alloc(bytes(64)), 64]
    return setup


def same_as_original(items):
    def changed(call):
        for item in items:  # another socket than the main one
            expected = call(item, original=True), call.observed
            assert (call(item), call.observed) == expected
    return changed


SENDS = [plain_send(NEIGHBOUR), plain_send("240.1.2.3")]
RECEIVES = [plain_receive([]), plain_receive([(b"hello", (NEIGHBOUR, 9000))])]
SEND_TO = {"name": SEND, "ret": "u32", "more": SOCKETS, "check": off(SENDS, same_as_original(SENDS))}
RECEIVE_FROM = {"name": RECEIVE, "ret": "u32", "more": SOCKETS, "check": off(RECEIVES, same_as_original(RECEIVES))}


INIT_PUNCH = {"name": "?InitPunchClient@CStormCore@@QEAAXXZ", "ret": "void",
              "fakes": {PUNCH: log("client", lambda r: (r.arg(0),), 0x99)}, "check": off([core], punch_changed)}


# The main socket: made by the original, then every packet to and from a game address goes our way.
MAKE, WORKS = "?CreateSocket@Socket@storm@@SAPEAV12@PEAVCoreImpl@2@W4SocketProtocol@12@IPEAVISocketInterceptorHandler@2@@Z", \
    "?GetError@Socket@storm@@UEBAHXZ"


def main_socket(w):
    net.update({"in": [], "threads": []})
    place["socket"] = w.alloc(struct.pack("<QI", w.alloc(struct.pack("<Q", w.va(WORKS)) * 32), 0x44) + bytes(0x80))
    return [w.alloc(bytes(0x20)), w.alloc(bytes(8))] + [w.alloc(bytes(0x400)) for _ in range(4)]


def main_socket_changed(call):
    from session import Session
    peer, port = "240.1.2.3", 9000
    with Session(call) as s:
        s.run(MAIN_INIT, main_socket(s.w), "u64")

        def keep():
            """One round of the thread that keeps the ways open."""
            s.m.calls = []
            try:
                s.m.call(net["threads"][0], [0], "u32")
            except Asleep:
                return [c[1:] for c in s.m.calls if c[0] == "sent"]

        assert keep() == [] and len(net["threads"]) == 2, "the server's address is looked up on a thread of its own"
        s.m.call(net["threads"][1], [0], "u32")

        def send(to):
            args = [place["socket"], ip_address(s.w, to, port), s.w.alloc(b"hello"), 5]
            assert s.run(SEND, args, "u32") == 5
            return [c[1:] for c in s.m.calls if c[0] == "sent"]

        def receive(*packets):
            net["in"] = list(packets)
            sender, data = ip_address(s.w, "0.0.0.0", 0), s.w.alloc(bytes(64))
            n = s.run(RECEIVE, [place["socket"], sender, data, 64], "u32")
            return n and (bytes(s.m.read(data, n)), unpack_address(s.m.read(sender + 0xC, 16)))

        server = (SERVER_ADDRESS, int(SERVER["server", "port"]))
        [(to, to_port, packet)] = keep()
        assert (to, to_port, packet[:5]) == (*server, b"FC4T\1"), "the hello, which makes this game known"
        assert packet[-6:] == bytes([10, 1, 168, 192]) + struct.pack("<H", port), "with the address in its own network"
        [(to, to_port, packet)] = send(peer)
        assert (to, to_port) == server, f"sent to {to}:{to_port}"
        assert packet[:5] == b"FC4T\3" and packet[9:13] == bytes([3, 2, 1, 240]) and packet[-5:] == b"hello"
        [(to, to_port, packet)] = send(NEIGHBOUR)
        assert (to, to_port, packet) == (NEIGHBOUR, port, b"hello"), "a real address is the original's"
        passed_on = b"FC4T\6" + bytes([3, 2, 1, 240]) + struct.pack("<H", port) + b"hi"
        assert receive() == 0
        assert receive((b"hello", (NEIGHBOUR, port)), (passed_on, (NEIGHBOUR, server[1])), (passed_on, server)) == (b"hi", (peer, port)), \
            "strangers' packets are left out, the server's is unwrapped"


MAIN_SOCKET = {"name": MAIN_INIT, "ret": "u64", "more": SOCKETS, "check": off([main_socket], main_socket_changed),
               "fakes": {MAKE: lambda r: place["socket"], WORKS: lambda r: 1}}

CASES = [{k: v for k, v in c.items() if k != "more"} | {"imports": IMPORTS | c.get("more", {})}
         for c in (ONLINE, POST_LOGIN, PREPARE, CLIENTS, LOGIN, JOB, CREATE_MODE, INIT_PUNCH, OWN_ADDRESS, MAIN_SOCKET, SEND_TO, RECEIVE_FROM)]
