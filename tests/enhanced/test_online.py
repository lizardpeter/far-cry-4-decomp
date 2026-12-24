"""P0090, P0091, P0092: the login, with and without a server in fc4_online.ini.

Without one (no file, or no address, or something in it that can't be used) every function behaves as the original.
tests/online plays the whole of it, with the original client and the server's process."""
import struct

SERVER = {("server", "address"): "192.0.2.7", ("server", "port"): "21007", ("server", "access_key"): "some-key",
          ("player", "name"): "Ajay", ("player", "password"): "correct horse"}
UNCHECKED = [SERVER | {("patches", p): "1"} for p in ("P0003", "P0004", "P0005")]  # no Uplay or Steam: no online play
UNUSABLE = [{}, *UNCHECKED, {("player", "name"): "Ajay"}, SERVER | {("server", "port"): "0"}, SERVER | {("server", "port"): "65536"},
            SERVER | {("server", "address"): "x" * 200}, SERVER | {("player", "name"): ""}, SERVER | {("player", "name"): "Ajay\u00e9"},
            SERVER | {("player", "password"): "x" * 129}, SERVER | {("server", "access_key"): "x" * 64}]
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
    assert text(wide(r, i)) == "C:\\Game\\bin\\fc4_online.ini", f"reads {wide(r, i)!r}"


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

CASES = [c | {"imports": IMPORTS} for c in (ONLINE, PREPARE, CLIENTS, LOGIN, JOB)]
