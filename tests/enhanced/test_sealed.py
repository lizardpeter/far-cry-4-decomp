"""P0174: what goes into and out of the library's socket. The protocol itself is tested against the real server in tests/online/run.py and against another
implementation of it in server/server/src/seal.rs."""
import struct

from session import Session

SEND = "?Send@Socket@rdv@@QEAAHPEAEIPEAVInetAddress@2@PEAVIOCompletionContext@2@@Z"
FILL = "?FillPacketQueueFromBuffer@UDPTransport@rdv@@AEAA_NPEAVQueuingSocket@2@PEAVBuffer@2@PEBVInetAddress@2@@Z"
ONLINE = "?Online@@YAPEBUOnlineSettings@@XZ"
SERVER, OTHER = struct.pack("<H", 2) + b"\x52\x08\xc0\x00\x02\x07" + bytes(8), struct.pack("<H", 2) + b"\x52\x08\xc0\x00\x02\x08" + bytes(8)
SYN, DATA = b"\x3f\x31\x20" + b"s" * 15, b"\x3f\x31\x72" + b"d" * 40
KEY_AT = 128 + 64 + 33 + 129 + 2  # OnlineSettings.server_key


class Wire(Session):
    def __init__(self, call, online=True, random=True):
        super().__init__(call)
        m, w = self.m, self.w
        self.sent, self.events, self.clock, self.filled, self.originals = [], [], 10000, [], []
        self.settings = w.alloc(bytes(KEY_AT) + b"\x09" + bytes(31))
        self.socket, self.address = w.alloc(bytes(0x90) + struct.pack("<Q", 0x77) + bytes(0x40)), w.alloc(SERVER)
        imports = {
            "sendto": lambda r: self.sent.append((r.arg(0), bytes(r.read(r.arg(1), r.arg(2) & 0xFFFFFFFF)), bytes(r.read(r.arg(4), 16)))) or 1,
            "WSASetEvent": lambda r: self.events.append(r.arg(0)) or 1,
            "SystemFunction036": lambda r: random and (r.write(r.arg(0), bytes(range(self.clock % 200, self.clock % 200 + 32))) or 1),
            "GetTickCount64": lambda r: self.clock, "AcquireSRWLockExclusive": lambda r: 0, "ReleaseSRWLockExclusive": lambda r: 0,
        }
        imports["#20"] = imports["sendto"]
        original = lambda name, log, v: {m.u64(m.recon.exports["__imp_original$" + name]): lambda r: log.append([r.arg(i) for i in range(4)]) or v}
        m.use({m.recon.exports[ONLINE]: lambda r: self.settings if online else 0, **original(SEND, self.originals, 0x55), **original(FILL, self.filled, 1)}, None,
              imports)

    def send(self, data):
        context = self.w.alloc(bytes(0x48) + struct.pack("<Q", 0xE0) + bytes(0x40))
        result = self.run(SEND, [self.socket, self.w.alloc(data), len(data), self.address, context], "u32")
        return result, self.m.read(context, 0x68)

    def fill(self, data, address=SERVER):
        content = self.w.alloc(data.ljust(1000, b"\0"))
        buffer = self.w.alloc(bytes(16) + struct.pack("<QII", content, len(data), 1000))
        assert self.run(FILL, [0x10, self.socket, buffer, self.w.alloc(address)], "u32") & 0xFF == 1
        return bytes(self.m.read(content, struct.unpack("<I", self.m.read(buffer + 0x18, 4))[0]))


def out(call):
    with Wire(call) as s:
        result, context = s.send(SYN)
        assert result == 0 and s.events == [0xE0] and context[0x20:0x22] == b"\x02\0", "the library thinks that it was sent"
        assert struct.unpack("<II", context[12:20]) == (len(SYN), 0)
        [(socket, hello, to)] = s.sent
        assert (socket, to, len(hello), hello[:5], hello[-4:]) == (0x77, SERVER, 57, b"FC4S\x01", bytes(4))
        s.send(SYN)
        assert len(s.sent) == 1, "not again at once"
        s.clock += 250
        s.send(SYN)
        assert s.sent[1:] == s.sent[:1], "the same hello, so an answer to either will do"
        # nothing but hellos before the answer, whatever the library wants to send
        s.clock += 250
        s.send(DATA)
        assert {d[4] for _, d, _ in s.sent} == {1} and not any(DATA[3:] in d or SYN[3:] in d for _, d, _ in s.sent)
        s.m.write(s.address, OTHER)
        s.send(SYN)
        assert s.sent[-1][2] == OTHER and s.sent[-1][1] != hello, "another server, another connection"
    with Wire(call, random=False) as s:
        s.send(SYN)
        assert s.sent == [], "without good random numbers there is no secret"
    with Wire(call, online=False) as s:
        assert s.send(SYN)[0] == 0x55 and len(s.originals) == 1 and s.sent == []


def taken(call):
    with Wire(call) as s:
        s.fill(DATA)
        s.send(SYN)
        for bad in (DATA, SYN, b"", b"FC4S", b"FC4S\x02" + bytes(52), b"FC4S\x03" + bytes(200), b"FC4S\x01" + bytes(52), b"FC4S\x02" + b"\xFF" * 995):
            s.fill(bad)
            s.fill(bad, OTHER)
        assert s.filled == [], "nothing gets to the library that isn't sealed by the server"
    with Wire(call, online=False) as s:
        assert s.fill(DATA) == DATA and len(s.filled) == 1


CASES = [{"name": SEND, "ret": "u32", "check": out}, {"name": FILL, "ret": "u32", "check": taken}]
