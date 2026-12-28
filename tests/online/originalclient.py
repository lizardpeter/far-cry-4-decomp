"""The original game's RendezVous client, running in the emulator of tests/differential, on a real UDP socket.

The game's own code does everything above the socket: jobs, PRUDP, encryption, compression, calls and results. With
`online`, the settings of an fc4_online.ini, the enhanced build's patches P0090 to P0092 are in place, and no others.
Windows is modelled here: sockets are this process's non-blocking UDP sockets, time is real time, and there are no threads
(the library's own single-threaded mode; the game's `Scheduler::Dispatch` is what pumps it, as in the game).

Only loopback addresses can be reached: anything else fails the call. No store, account or game service is started.
"""
import os
import random
import socket
import struct
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests" / "differential")]
from harness import CallFailed, MODELS, Machine  # noqa: E402
from tables import read_tsv  # noqa: E402

POOL, POOL_SIZE = 0x20000000, 0x10000000
# Core::Core's threading switches; both off is the library's single-threaded mode
USE_THREADS, WORKER_THREADS = 0x182C81DD3, 0x182C81DD2
PATCHES = {"P0090", "P0091", "P0092", "P0174"}
WSA_IO_PENDING, WSAEWOULDBLOCK, WSA_WAIT_TIMEOUT = 997, 10035, 0x102


def address(b):
    """sockaddr_in -> (host, port)"""
    return socket.inet_ntoa(b[4:8]), struct.unpack(">H", b[2:4])[0]


def sockaddr(host, port):
    return struct.pack("<H", 2) + struct.pack(">H", port) + socket.inet_aton(host) + bytes(8)


class OriginalClient:
    def __init__(self, originals=ROOT / "originals", online=None):
        self.m = m = Machine("pc_proto", originals, enhanced=online is not None)
        self.ini = online or {}
        self.next, self.free_blocks, self.sizes = POOL, {}, {}
        m.mu.mem_map(POOL, POOL_SIZE)
        m.alloc = self.alloc
        self.sockets, self.handle, self.events, self.pending, self.received = {}, 0x100, {}, {}, {}
        self.random = random.Random(4)
        self.error, self.tls, self.cache = 0, {}, {}
        self.began, self.packets = time.monotonic(), []
        fakes = {
            "?EalMemAlloc@@YAPEAXKKKK@Z": lambda r: self.alloc(r.arg(0) & 0xFFFFFFFF),
            "?DoFree@CMemMngPrivate@@YAXPEAX@Z": lambda r: self.free(r.arg(0)),
            "?NMalloc@CMemMng@@SAPEAXKK@Z": lambda r: self.alloc(r.arg(0) & 0xFFFFFFFF),
            "?FrameAlloc@CMemMng@@SAPEAXI@Z": lambda r: self.alloc(r.arg(0) & 0xFFFFFFFF),
            "?FrameFree@CMemMng@@SAXPEAX@Z": lambda r: self.free(r.arg(0)),
            "?NFree@CMemMng@@SAXPEAX@Z": lambda r: self.free(r.arg(0)),
            # the two that go through C++ streams, which aren't modelled
            "?SetFromString@qUUID@rdv@@QEAA_NAEBVString@2@@Z": self.uuid_from_text,
            "?GetStringValue@qUUID@rdv@@QEBA?AVString@2@XZ": self.uuid_to_text,
            "?EalMemLibInit@@YA_NK@Z": lambda r: 1,
            "?EalLogLibInit@@YA_NK@Z": lambda r: 1,
        }
        m.use({k: v for k, v in fakes.items() if k in m.vas}, imports=self.models())
        if online is not None:  # as the DLL's loader does it
            for r in read_tsv(ROOT / "build" / "pc_proto" / "enhanced" / "redirects.tsv"):
                if r["patch"] in PATCHES:
                    at = int(r["va"], 16)
                    m.mu.mem_write(at, b"\xE9" + struct.pack("<i", m.recon.exports[r["name"]] - at - 5))

    # --- memory: blocks keep their size's place, so a long run doesn't use the pool up
    def alloc(self, n):
        n = (n + 0x1F) & ~0xF
        blocks = self.free_blocks.get(n)
        if blocks:
            va = blocks.pop()
            self.m.mu.mem_write(va, bytes(n))
        else:
            va, self.next = self.next, self.next + n
            if self.next > POOL + POOL_SIZE:
                raise CallFailed("out of memory")
        self.sizes[va] = n
        return va

    def free(self, va):
        if va:
            if va not in self.sizes:
                raise CallFailed(f"free of {va:X}, which wasn't allocated")
            n = self.sizes.pop(va)
            self.m.mu.mem_write(va, b"\xDD" * n)
            self.free_blocks.setdefault(n, []).append(va)
        return 0

    @staticmethod
    def uuid_from_text(r):
        r.write(r.arg(0), uuid.UUID(r.m.cstr(r.m.u64(r.arg(1))).decode()).bytes_le)
        return 1

    def uuid_to_text(self, r):  # an rdv::String: a pointer behind its size
        text = str(uuid.UUID(bytes_le=r.read(r.arg(0), 16))).encode() + b"\0"
        p = self.alloc(4 + len(text))
        r.write(p, struct.pack("<I", len(text)) + text)
        r.write(r.arg(1), struct.pack("<Q", p + 4))
        return r.arg(1)

    # --- Windows
    def models(self):
        k = self

        def new_socket(r):
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setblocking(False)
            k.handle += 4
            k.sockets[k.handle] = s
            return k.handle

        def bind(r):
            _, port = address(r.read(r.arg(1), 16))
            try:
                k.sockets[r.arg(0)].bind(("127.0.0.1", port))
            except OSError:
                k.error = 10048
                return -1
            return 0

        def getsockname(r):
            r.write(r.arg(1), sockaddr(*k.sockets[r.arg(0)].getsockname()))
            return 0

        def send(k_, data, to):
            host, port = address(to)
            if not host.startswith("127."):
                raise CallFailed(f"a packet to {host}:{port}, outside this machine")
            k.packets.append(("out", (host, port), data))
            k_.sendto(data, (host, port))

        def sendto(r):
            n = r.arg(2) & 0xFFFFFFFF
            send(k.sockets[r.arg(0)], r.read(r.arg(1), n), r.read(r.arg(4), 16))
            return n

        def receive(s, limit):
            try:
                data, peer = s.recvfrom(65536)
            except BlockingIOError:
                k.error = WSAEWOULDBLOCK
                return None
            k.packets.append(("in", peer, data))
            return data[:limit], peer

        def recvfrom(r):
            got = receive(k.sockets[r.arg(0)], r.arg(2) & 0xFFFFFFFF)
            if got is None:
                return -1
            r.write(r.arg(1), got[0])
            r.write(r.arg(4), sockaddr(*got[1]))
            return len(got[0])

        def wsasendto(r):
            n, _, buf = struct.unpack("<IIQ", r.read(r.arg(1), 16))
            send(k.sockets[r.arg(0)], r.read(buf, n), r.read(r.arg(5), 16))
            r.write(r.arg(3), struct.pack("<I", n))
            if r.arg(7):  # Windows says so by the event too, even if it was over at once
                k.events[r.m.u64(r.arg(7) + 24)] = True
            return 0

        def wsarecvfrom(r):
            # one overlapped receive for each socket: (buffer, limit, count, from, event, overlapped)
            n, _, buf = struct.unpack("<IIQ", r.read(r.arg(1), 16))
            overlapped = r.arg(7)
            event = r.m.u64(overlapped + 24)
            s = k.sockets[r.arg(0)]
            got = receive(s, n)
            if got is None:
                k.pending[r.arg(0)] = (buf, n, r.arg(3), r.arg(5), event, overlapped)
                k.error = WSA_IO_PENDING
                return -1
            r.write(buf, got[0])
            r.write(r.arg(3), struct.pack("<I", len(got[0])))
            r.write(r.arg(5), sockaddr(*got[1]))
            k.received[overlapped] = len(got[0])
            return 0

        def overlapped_result(r):
            r.write(r.arg(2), struct.pack("<I", k.received[r.arg(1)]))
            r.write(r.arg(4), bytes(4))
            return 1

        def poll():
            for h, (buf, n, count, peer, event, overlapped) in list(k.pending.items()):
                if h not in k.sockets:
                    del k.pending[h]
                elif (got := receive(k.sockets[h], n)) is not None:
                    del k.pending[h]
                    k.m.write(buf, got[0])
                    k.m.write(count, struct.pack("<I", len(got[0])))
                    k.m.write(peer, sockaddr(*got[1]))
                    k.events[event] = True
                    k.received[overlapped] = len(got[0])

        def wait(r):
            poll()
            n, handles = r.arg(0) & 0xFFFFFFFF, r.arg(1)
            for i in range(n):
                if k.events.get(r.m.u64(handles + 8 * i)):
                    return i
            return WSA_WAIT_TIMEOUT

        def event(r):
            k.handle += 4
            k.events[k.handle] = False
            return k.handle

        def set_event(value):
            def model(r):
                k.events[r.arg(0)] = value
                return 1
            return model

        def ioctl(r):  # SIO_GET_INTERFACE_LIST: one interface, loopback's address, marked up and not loopback
            row = struct.pack("<II", 3, 0)[:4] + sockaddr("127.0.0.1", 0) + bytes(8)
            row += sockaddr("127.255.255.255", 0) + bytes(8) + sockaddr("255.0.0.0", 0) + bytes(8)
            r.write(r.arg(4), row.ljust(0x4C, b"\0"))
            r.write(r.arg(6), struct.pack("<I", 0x4C))
            return 0

        def close(r):
            k.sockets.pop(r.arg(0)).close()
            return 0

        def inet_addr(r):
            try:
                return struct.unpack("<I", socket.inet_aton(r.cstr(0).decode()))[0]
            except OSError:
                return 0xFFFFFFFF

        def inet_ntoa(r):
            va = k.cache.setdefault("inet_ntoa", None) or k.cache.__setitem__("inet_ntoa", k.alloc(32))
            va = k.cache["inet_ntoa"]
            r.write(va, socket.inet_ntoa(struct.pack("<I", r.arg(0) & 0xFFFFFFFF)).encode() + b"\0")
            return va

        def no_dns(r):
            raise CallFailed(f"a name to resolve: {r.cstr(0).decode()}")

        def cs(r):
            return 0

        def module_name(r):
            r.write(r.arg(1), "C:\\game\\bin\\FC64.dll\0".encode("utf-16-le"))
            return 20

        def ini(r):
            section, key = r.m.wstr(r.arg(0)), r.m.wstr(r.arg(1))
            if r.m.wstr(r.arg(5)) != "C:\\game\\Saved\\fc4_online.ini":
                raise CallFailed("another settings file")
            return k.ini.get((section, key))

        def ini_string(r):
            v, size = ini(r), r.arg(4) & 0xFFFFFFFF
            text = (r.m.wstr(r.arg(2)) if v is None else v)[:size - 1]
            r.write(r.arg(3), (text + "\0").encode("utf-16-le"))
            return len(text)

        def ini_int(r):
            if r.m.wstr(r.arg(0)) == "patches":  # fc4_enhanced.ini, with the patches that leave out Uplay and Steam off
                return 0
            if r.m.wstr(r.arg(3)) != "C:\\game\\Saved\\fc4_online.ini":
                raise CallFailed("another settings file")
            v = k.ini.get((r.m.wstr(r.arg(0)), r.m.wstr(r.arg(1))))
            return r.arg(2) & 0xFFFFFFFF if v is None else int(v)

        swap16 = lambda r: int.from_bytes((r.arg(0) & 0xFFFF).to_bytes(2, "little"), "big")
        swap32 = lambda r: int.from_bytes((r.arg(0) & 0xFFFFFFFF).to_bytes(4, "little"), "big")

        def tls_alloc(r):
            k.tls[len(k.tls)] = 0
            return len(k.tls) - 1

        def tls_set(r):
            k.tls[r.arg(0)] = r.arg(1)
            return 1

        def counter(r):
            r.write(r.arg(0), struct.pack("<Q", int((time.monotonic() - k.began) * 10_000_000) + 10_000_000))
            return 1

        def frequency(r):
            r.write(r.arg(0), struct.pack("<Q", 10_000_000))
            return 1

        def system_time(r):
            t = time.gmtime()
            r.write(r.arg(0), struct.pack("<8H", t.tm_year, t.tm_mon, (t.tm_wday + 1) % 7, t.tm_mday, t.tm_hour,
                                          t.tm_min, t.tm_sec, 0))
            return 0

        def formatted(r, out, size, fmt, args):
            text = self.printf(r, fmt, args)
            data = text[:size - 1] if size is not None else text
            r.write(out, data + b"\0")
            return len(text) if size is None or len(text) < size else -1

        def varargs(r, first):
            rsp = r.mu.reg_read(__import__("unicorn").x86_const.UC_X86_REG_RSP)
            return lambda i: r.arg(first + i)

        def order(a, b):
            return (0 if a == b else -1 if a < b else 1) & 0xFFFFFFFF

        def strncpy(r):
            n = r.arg(2)
            r.write(r.arg(0), r.cstr(1)[:n].ljust(n, b"\0"))
            return r.arg(0)

        def memchr(r):
            at = r.read(r.arg(0), r.arg(2)).find(bytes([r.arg(1) & 0xFF]))
            return r.arg(0) + at if at >= 0 else 0

        def number(text, base):
            import re
            found = re.match(rb"\s*([-+]?[0-9a-zA-Z]+)", text)
            digits = found[1].decode() if found else "0"
            while digits:
                try:
                    return int(digits, base)
                except ValueError:
                    digits = digits[:-1]
            return 0

        def now(r):
            if r.arg(0):
                r.write(r.arg(0), struct.pack("<Q", int(time.time())))
            return int(time.time())

        ms = lambda r: int((time.monotonic() - k.began) * 1000) + 1000
        return {
            "WSASocketA": new_socket, "WSASendTo": wsasendto, "WSARecvFrom": wsarecvfrom, "WSAIoctl": ioctl,
            "WSAGetOverlappedResult": overlapped_result, "WSACreateEvent": event, "WSAResetEvent": set_event(False), "WSASetEvent": set_event(True),
            "WSACloseEvent": lambda r: k.events.pop(r.arg(0), None) and 1 or 1, "WSAWaitForMultipleEvents": wait,
            "bind": bind, "closesocket": close, "getsockname": getsockname, "htonl": swap32,
            "htons": swap16, "ioctlsocket": lambda r: 0, "inet_addr": inet_addr,
            "inet_ntoa": inet_ntoa, "ntohl": swap32, "ntohs": swap16, "recvfrom": recvfrom,
            "sendto": sendto, "setsockopt": lambda r: 0, "socket": new_socket,
            "gethostbyname": no_dns, "WSAGetLastError": lambda r: k.error, "WSAStartup": lambda r: 0,
            "WSACleanup": lambda r: 0, "inet_pton": lambda r: 0,
            "CreateEventA": event, "SetEvent": set_event(True), "ResetEvent": set_event(False),
            "CloseHandle": lambda r: 1, "WaitForSingleObject": lambda r: 0 if k.events.get(r.arg(0)) else WSA_WAIT_TIMEOUT,
            "GetModuleHandleW": lambda r: r.m.original.base, "GetModuleFileNameW": module_name,
            "GetPrivateProfileStringW": ini_string, "GetPrivateProfileIntW": ini_int, "WriteFile": lambda r: 1,
            "EnterCriticalSection": cs, "LeaveCriticalSection": cs, "InitializeCriticalSection": cs,
            "DeleteCriticalSection": cs, "InitializeCriticalSectionAndSpinCount": lambda r: 1,
            "TlsAlloc": tls_alloc, "TlsSetValue": tls_set, "TlsGetValue": lambda r: k.tls.get(r.arg(0), 0),
            "TlsFree": lambda r: 1, "timeGetTime": ms, "GetTickCount": ms,
            "QueryPerformanceCounter": counter, "QueryPerformanceFrequency": frequency,
            "AcquireSRWLockExclusive": cs, "ReleaseSRWLockExclusive": cs, "GetTickCount64": ms,
            "SystemFunction036": lambda r: r.write(r.arg(0), os.urandom(r.arg(1) & 0xFFFFFFFF)) or 1,
            "?_Swap_all@_Container_base0@std@@QEAAXAEAU12@@Z": lambda r: 0,  # empty outside of debug builds
            "GetSystemTime": system_time, "GetLocalTime": system_time, "Sleep": lambda r: 0,
            "_mbscmp": lambda r: order(r.cstr(0), r.cstr(1)), "_mbsicmp": lambda r: order(r.cstr(0).lower(), r.cstr(1).lower()),
            "_mbsnbcpy": strncpy, "strncpy": strncpy, "_mbsstr": MODELS["strstr"],
            "memchr": memchr, "atoi": lambda r: number(r.cstr(0), 10), "strtol": lambda r: number(r.cstr(0), r.arg(2) or 10),
            "strtoul": lambda r: number(r.cstr(0), r.arg(2) or 10),
            "isdigit": lambda r: int(chr(r.arg(0) & 0xFF).isdigit()), "isalpha": lambda r: int(chr(r.arg(0) & 0xFF).isalpha()),
            "isspace": lambda r: int(chr(r.arg(0) & 0xFF).isspace()),
            "isalnum": lambda r: int(chr(r.arg(0) & 0xFF).isalnum()),
            "malloc": lambda r: k.alloc(r.arg(0)), "free": lambda r: k.free(r.arg(0)),
            "??2@YAPEAX_K@Z": lambda r: k.alloc(r.arg(0)), "??3@YAXPEAX@Z": lambda r: k.free(r.arg(0)),
            "??_V@YAXPEAX@Z": lambda r: k.free(r.arg(0)), "_time64": now, "rand": lambda r: k.random.randrange(0x8000),
            "srand": lambda r: 0, "SwitchToThread": lambda r: 0,
            "DecodePointer": lambda r: r.arg(0), "EncodePointer": lambda r: r.arg(0), "_lock": cs, "_unlock": cs,
            "__dllonexit": lambda r: r.arg(0), "atexit": lambda r: 0, "_onexit": lambda r: 0, "GetLastError": lambda r: 0, "SetLastError": lambda r: 0,
            "GetCurrentProcessId": lambda r: 4242, "GetCurrentProcess": lambda r: MASK64,
            "_vsnprintf": lambda r: formatted(r, r.arg(0), r.arg(1), r.arg(2),
                                              lambda i, a=r.arg(3): r.m.u64(a + 8 * i)),
            "vsprintf": lambda r: formatted(r, r.arg(0), None, r.arg(1), lambda i, a=r.arg(2): r.m.u64(a + 8 * i)),
            "sprintf": lambda r: formatted(r, r.arg(0), None, r.arg(1), varargs(r, 2)),
            "_snprintf": lambda r: formatted(r, r.arg(0), r.arg(1), r.arg(2), varargs(r, 3)),
        }

    def printf(self, r, fmt, arg):
        """%d %u %x %s %c with flags and widths, which is all the library uses."""
        import re
        n = -1

        def one(match):
            nonlocal n
            if match[0] == b"%%":
                return b"%"
            n += 1
            v, kind = arg(n), match[0][-1:]
            spec = re.sub(rb"[lhI6L4]+(?=.$)", b"", match[0]) if kind != b"s" else match[0]
            if kind == b"s":
                return spec % (r.m.cstr(v) if v else b"(null)")
            if kind == b"c":
                return bytes([v & 0xFF])
            wide = b"ll" in match[0] or b"I64" in match[0]
            v &= MASK64 if wide else 0xFFFFFFFF
            if kind in b"di" and v >> (63 if wide else 31):
                v -= 1 << (64 if wide else 32)
            return spec.replace(b"u", b"d").replace(b"p", b"X") % v
        return re.sub(rb"%[-+ #0]*\d*(?:\.\d+)?(?:ll|I64|l|h)?[diuxXscp%]", one, r.m.cstr(fmt))

    # --- calling the original
    def call(self, name, *args, ret="u64"):
        va = name if isinstance(name, int) else self.va(name)
        out = self.m.call(va, list(args), ret)
        self.m.journal.clear()
        self.m.calls.clear()
        return out

    def va(self, name):
        return self.m.vas[name][0]

    def method(self, this, slot, *args, ret="u64"):
        """A virtual call, by the offset of its slot."""
        return self.call(self.m.u64(self.m.u64(this) + slot), this, *args, ret=ret)

    def u32(self, va):
        return struct.unpack("<I", self.m.read(va, 4))[0]

    def string(self, text):
        """A pointer to a new rdv::String."""
        t = self.alloc(len(text) + 1)
        self.m.write(t, text.encode() + b"\0")
        s = self.alloc(8)
        self.call("??0String@rdv@@QEAA@PEBD@Z", s, t)
        return s

    def text(self, s):
        """The text of an rdv::String."""
        p = self.m.u64(s)
        return self.m.cstr(p).decode("utf-8", "replace") if p else ""

    # --- the library
    def initialize(self, access_key):
        """COnlineServicesManagerImp::Initialize's RendezVous part."""
        # the library's own static initializers; the emulator doesn't run the DLL's start
        for name in sorted((n for n in self.m.vas if n.startswith("??__E") and "@rdv@@" in n), key=self.va):
            self.call(name, ret="void")
        self.m.write(USE_THREADS, b"\0")
        self.m.write(WORKER_THREADS, b"\0")
        self.call("?CreateGlobals@OnlineCore@rdv@@YAXXZ", ret="void")
        self.call("?RendezVousInitialize@rdv@@YAXXZ", ret="void")
        self.call("?SetSandboxAccessKey@BackEndServices@rdv@@SAXAEBVString@2@@Z", self.string(access_key), ret="void")

    def scheduler(self):
        core = self.call("?_GetInstance@Core@rdv@@CAPEAV12@XZ")
        return self.m.u64(core + 0x10)

    def dispatch(self):
        """One frame: COnlineServicesManagerImp's Scheduler::Dispatch(30, 0)."""
        self.call("?Dispatch@Scheduler@rdv@@QEAAXII@Z", self.scheduler(), 30, 0, ret="void")

    def context(self):
        c = self.alloc(0x100)
        self.call("??0CallContext@rdv@@QEAA@XZ", c)
        return c

    def state(self, context):
        """(state, result code): 1 is running, 2 success, 3 failure, 4 cancelled"""
        return self.u32(context + 0x14), self.u32(context + 0x60)

    def finish(self, context, timeout=15.0):
        end = time.monotonic() + timeout
        while self.state(context)[0] == 1:
            if time.monotonic() > end:
                raise CallFailed("the call didn't finish in time")
            self.dispatch()
            time.sleep(0.002)
        return self.state(context)


class GameClient(OriginalClient):
    """CRendezVousClientImpl, the game's own wrapper, with everything below it."""

    def start(self):
        self.initialize("not the server's key")
        self.impl = self.alloc(0x50)
        self.call("??0CRendezVousClientImpl@@QEAA@E@Z", self.impl, 3)
        self.param = self.alloc(0x48)
        self.call("??0CLoginOperationParam@@QEAA@XZ", self.param)
        self.m.write(self.param + 0x10, struct.pack("<I", 1000))  # references: it stays
        # without P0091 a facade needs Ubisoft's web services, which don't exist here
        self.call("?PrepareData@CRendezVousClientImpl@@MEAAXV?$CSmartPtr@VCLoginOperationParam@@@@PEAVFacade@"
                  "ubiservices@@@Z", self.impl, self.pointer(self.param), 0xBAD0, ret="void")
        self.facade = self.m.u64(self.impl + 0x28)

    def pointer(self, value):
        p = self.alloc(8)
        self.m.write(p, struct.pack("<Q", value))
        return p

    def credentials(self):
        return self.call("?GetCredentials@Facade@rdv@@QEAAPEAVCredentials@2@XZ", self.facade)

    def protocol_context(self, credentials=0):
        c = self.alloc(200)
        self.call("??0ProtocolCallContext@rdv@@QEAA@PEAVCredentials@1@@Z", c, credentials)
        return c

    def services(self, flags):
        """The managed clients the game makes for these account flags."""
        self.call("?PrepareServiceClients@CRendezVousClientImpl@@UEAAXK@Z", self.impl, flags, ret="void")

    def login(self, timeout=15.0):
        """(state, result code) of the login."""
        context, wrapper = self.protocol_context(), self.alloc(0x20)
        self.m.write(wrapper + 0x18, struct.pack("<Q", context))
        started = self.call("?Login@CRendezVousClientImpl@@UEAA_NV?$CSmartPtr@VCLoginOperationParam@@@@AEAV"
                            "CServiceCallContext_RdV@@@Z", self.impl, self.pointer(self.param), wrapper, ret="bool")
        return self.finish(context, timeout) if started else (None, None)

    # --- the library's lists and objects, by the offsets its serializers use
    def list_of(self, values, size=0x20):
        """A qList: a ring of nodes (next, previous, value), and their number."""
        nodes = [self.alloc(0x10 + max(size, 0xA0)) for _ in range(len(values) + 1)]
        for i, node in enumerate(nodes):
            self.m.write(node, struct.pack("<QQ", nodes[(i + 1) % len(nodes)], nodes[i - 1]))
            if i:
                self.m.write(node + 0x10, values[i - 1])
        return struct.pack("<QQQ", nodes[0], len(values), 0)

    def items(self, at):
        head = self.m.u64(at)
        node, out = self.m.u64(head), []
        while node != head:
            out.append(node + 0x10)
            node = self.m.u64(node)
        return out

    def properties(self, values):
        return self.list_of([struct.pack("<QII", 0, k, v) for k, v in values.items()])

    def block(self, *parts):
        data = b"".join(parts)
        va = self.alloc(len(data) + 0x40)
        self.m.write(va, data)
        return va

    def key(self, session):
        return self.block(struct.pack("<QII", 0, 1, session))

    def sessions(self, method, *args, timeout=10.0):
        """A call of the original's GameSessionClient. (state, result code)"""
        client = self.call("?GetGameSessionClient@CRendezVousClientImpl@@UEAAPEAVGameSessionClient@rdv@@XZ", self.impl)
        context = self.protocol_context(self.credentials())
        name = next(n for n in self.m.vas if n.startswith(f"?{method}@GameSessionClient@rdv@@"))
        if not self.call(name, client, context, *args, ret="bool"):
            return None, None
        return self.finish(context, timeout)

    def create_session(self, properties):
        key = self.key(0)
        result = self.sessions("CreateSession", self.block(struct.pack("<QQ", 0, 1), self.properties(properties)), key)
        return result, self.u32(key + 0xC)

    def search_result(self, at):
        return {"type": self.u32(at + 0x10), "id": self.u32(at + 0x14), "host": self.m.read(at + 0x18, 16),
                "urls": [self.m.cstr(self.call("?GetURL@StationURL@rdv@@QEBAPEBDXZ", u)).decode()
                         for u in self.items(at + 0x28)],
                "properties": {self.u32(p + 8): self.u32(p + 0xC) for p in self.items(at + 0x48)}}

    def search_sessions(self, properties, query=0):
        out = self.block(self.list_of([]))
        what = self.block(struct.pack("<QII", 0, 1, query), self.properties(properties))
        result = self.sessions("SearchSessions", what, out)
        return result, [self.search_result(at) for at in self.items(out)]

    def get_session(self, session):
        out = self.alloc(0x100)
        self.call("??0GameSessionSearchResult@rdv@@QEAA@XZ", out)
        return self.sessions("GetSession", self.key(session), out), self.search_result(out)

    def add_participants(self, session, public=(), private=()):
        # the order is that of CGameMatchmakingProvider_RdV::AddPlayer (180B006A0), by GetUsePublicSlot
        return self.sessions("AddParticipants", self.key(session), self.block(self.list_of(list(public))),
                             self.block(self.list_of(list(private))))

    def remove_participants(self, session, players):
        return self.sessions("RemoveParticipants", self.key(session), self.block(self.list_of(list(players))))

    def update_session(self, session, properties):
        return self.sessions("UpdateSession", self.block(struct.pack("<QQII", 0, 0, 1, session),
                                                         self.properties(properties)))

    def abandon_session(self, session):
        return self.sessions("AbandonSession", self.key(session))

    def participants(self, session, offset=0, size=32):
        out = self.block(self.list_of([]))
        result = self.sessions("GetParticipants", self.key(session), self.block(struct.pack("<QII", 0, offset, size)), out)
        return result, [self.m.read(at + 8, 16) for at in self.items(out)]

    def register_urls(self, urls):
        values = []
        for text in urls:
            t, u = self.block(text.encode() + b"\0"), self.alloc(0xA0)
            self.call("??0StationURL@rdv@@QEAA@PEBD@Z", u, t)
            values.append(self.m.read(u, 0x98))
        return self.sessions("RegisterURLs", self.block(self.list_of(values)))

    def player(self):
        """The player's id, from the original's credentials."""
        return self.m.read(self.credentials() + 0x14, 16)

    def connected(self):
        return bool(self.call("?IsRdvConnected@CRendezVousClientImpl@@UEBA_NXZ", self.impl, ret="bool"))


MASK64 = 0xFFFFFFFFFFFFFFFF
