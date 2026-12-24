"""external/technology-group/online/rendezvous: what puts the client's packets and messages into bytes and back.

core/buffer.cpp, core/bytestream.cpp, core/encryption/rc4/rc4encryption.cpp, transport/interface/message.cpp,
transport/udp/packetin.cpp, transport/udp/packetout.cpp, ddltypes/onlinecoretypes.cpp"""
import random
import struct

NO_OP, POOL = "?s_bNoOp@MutexPrimitive@rdv@@0_NA", "?s_pDataBufferPool@Buffer@rdv@@1PEAV?$FixedSizeMemoryPool@$0EAA@$0CA@@2@EA"
SETTINGS, SETTINGS_SIZE = 0x1831D0398, 0xD8  # Stream's, one for each type
ALLOCATE = "?Allocate@?$FixedSizeMemoryPool@$0EAA@$0CA@@rdv@@QEAAPEAXXZ"
FREE = "?Free@?$FixedSizeMemoryPool@$0EAA@$0CA@@rdv@@QEAAXPEAX@Z"
DO_FREE = "?DoFree@CMemMngPrivate@@YAXPEAX@Z"
SIGNAL = "?SignalError@SystemError@rdv@@SAXPEBDIII@Z"
SIZES = [0, 1, 2, 3, 4, 5, 7, 8, 63, 64, 1023, 1024, 1025, 1500]
KEY = b"CD&ML"


def log(name, count, fn):
    def model(r):
        r.m.calls.append((name, *(r.arg(i) & 0xFFFFFFFF for i in range(count))))
        return fn(r)
    return model


MEMORY = {ALLOCATE: log("pool", 0, lambda r: r.alloc(1024)), FREE: log("unpool", 0, lambda r: r.m.free(r.arg(1))),
          DO_FREE: log("free", 0, lambda r: r.m.free(r.arg(0))),
          "?EalMemAlloc@@YAPEAXKKKH@Z": log("malloc", 4, lambda r: r.alloc(r.arg(0) & 0xFFFFFFFF)),
          SIGNAL: log("error", 4, lambda r: 0)}





def octets(n, seed=0):
    return random.Random(n * 100 + seed).randbytes(n)


def buffer(w, data, size=1024, content=None):
    """A Buffer of `size` bytes with `data`; from the pool or the heap, as the library has it."""
    w.u64(w.va(POOL), w.alloc(0x30))
    block = w.alloc(data.ljust(1024 if 0 < size <= 1024 else size, b"\0")) if size else 0
    return w.alloc(struct.pack("<QQQII", w.va("??_7Buffer@rdv@@6B@"), 1, block, len(data) if content is None else content, size))


def stream(w, data, position=0, size=1024, content=None):
    """A ByteStream, with the room of a Message."""
    return w.alloc(struct.pack("<QQQQ", w.va("??_7Message@rdv@@6B@"), 0, buffer(w, data, size, content), position)
                   + bytes(0x40))


def on_buffer(data, *args, **more):
    return lambda w: [buffer(w, data, **more), *(a(w) if callable(a) else a for a in args)]


def on_stream(data, *args, **more):
    return lambda w: [stream(w, data, **more), *(a(w) if callable(a) else a for a in args)]


def there(n):
    """Room for a result."""
    return lambda w: w.alloc(b"\xCD" * n)


def text(s):
    return lambda w: w.cstr(s)


BUFFERS = [(octets(n), size) for n in SIZES for size in (n, 1024, 2048) if size >= n]
COPIES = [on_buffer(a, lambda w, b=b, size=size: buffer(w, b, size=size), size=max(len(a), room))
          for a in (b"", b"abc", octets(1000)) for room in (0, 16, 1024) for b, size in BUFFERS[::3]]


# --- RC4
def state(key):
    s, j = list(range(256)), 0
    for i in range(256):
        j = (j + s[i] + key[i % len(key)]) & 255
        s[i], s[j] = s[j], s[i]
    return bytes(s)


def rc4(w, key=KEY, ready=True, threads=False):
    w.u8(w.va(NO_OP), not threads)
    k = w.alloc(key) if key else 0
    section = w.alloc(struct.pack("<Q", 0x1111) + bytes(0x28))
    return w.alloc(struct.pack("<QQQQQQ", w.va("??_7RC4Encryption@rdv@@6B@"), w.va("??_7Key@rdv@@6B@"), 1, k, k + len(key),
                               k + len(key)) + bytes(0x10) + struct.pack("<II", 5, 64)
                   + (state(key) if ready and key else bytes(256)) + b"\x77" * 0x100 + bytes(8) + struct.pack("<Q", section))


def run_rc4(data, second=False, **more):
    def setup(w):
        args = [rc4(w, **more), buffer(w, data)]
        return args + [buffer(w, b"old content")] if second else args
    return setup


SECTIONS = {"EnterCriticalSection": log("enter", 1, lambda r: 0), "LeaveCriticalSection": log("leave", 1, lambda r: 0)}
CHRONO = {"?Reset@HighResolutionChrono@rdv@@QEAAXXZ": log("reset", 1, lambda r: 0),
          "?GetElapsed@HighResolutionChrono@rdv@@QEAA_K_N@Z": log("elapsed", 1, lambda r: 0)}
RC4 = [dict(data=octets(n)) for n in (0, 1, 5, 255, 256, 300, 1000)] + [
    dict(data=b"abcdef", threads=True), dict(data=b"abcdef", key=b""), dict(data=b"abcdef", key=octets(64))]


# --- packets
def settings(w, encryption=True, compression=True, bundling=True, seed=0x74736574):
    w.u8(w.va(NO_OP), 1)
    w.u8(0x1831D02B3, 0)  # one set of settings for all threads
    e = rc4(w) if encryption else 0
    for kind in range(9):
        w.write(SETTINGS + kind * SETTINGS_SIZE, struct.pack("<QQQQQ", seed + kind, w.alloc(0xD0) if compression else 0,
                                                              e, 0x1234, bundling))


def packet(w, kind, flags, payload, key=None, stream_type=3, content=None):
    data = struct.pack("<QQQQ", 0, 1, 0, 0) + struct.pack("<BBBBIHxxIB7x", stream_type << 4 | 15, 0x31, kind | flags, 0x42,
                                                        0xDEADBEEF, 0x1234, 0xCAFEF00D, 7)
    data += struct.pack("<Q", 0 if payload is None else buffer(w, payload, content=content)) + bytes(0xA0)
    return w.alloc(data + struct.pack("<Q", 0 if key is None else buffer(w, key)) + bytes(0x40))


def put(r, va, data):
    """Fills a Buffer, as the compression does."""
    b = struct.unpack("<Q", r.read(va + 0x10, 8))[0]
    r.write(b, data)
    r.write(va + 0x18, struct.pack("<I", len(data)))


def content(r, va):
    data, n = struct.unpack("<QI", r.read(va + 0x10, 12))
    return r.read(data, n)


def compress(r):
    put(r, r.arg(2), b"\0" + content(r, r.arg(1)))
    return 0


def decompress(r):
    data = content(r, r.arg(1))
    if data[:1] != b"\0":
        return 1
    put(r, r.arg(1), data[1:])
    return 0


PACKET_FAKES = MEMORY | {
    "?Compress@CompressionAlgorithm@rdv@@QEAA?AW4CompressStatus@12@AEBVBuffer@2@PEAV42@@Z": compress,
    "?Decompress@CompressionAlgorithm@rdv@@QEAA?AW4DecompressStatus@12@PEAVBuffer@2@@Z": decompress,
    "?SetKey@EncryptionAlgorithm@rdv@@UEAA_NPEBEI@Z": log("key", 3, lambda r: 1)}


def pack(kind, flags, payload, before=b"", key=None, **more):
    def setup(w):
        settings(w, **more)
        return [packet(w, kind, flags, payload, key), stream(w, before)]
    return setup


def cipher(data, key=KEY):
    s, i, j, out = list(state(key)), 0, 0, bytearray()
    for b in data:
        i = (i + 1) & 255
        j = (j + s[i]) & 255
        s[i], s[j] = s[j], s[i]
        out.append(b ^ s[(s[i] + s[j]) & 255])
    return bytes(out)


def checksum(data, seed):
    data = data + bytes(-len(data) % 4)
    return (seed + sum(struct.unpack(f"<{len(data) // 4}I", data))) & 0xFFFFFFFF


def wire(kind, flags, payload, seed=0x74736577, stream_type=3):
    out = struct.pack("<BBBBIH", stream_type << 4 | 15, 0x31, kind | flags, 0x42, 0xDEADBEEF, 0x1234)
    out += struct.pack("<I", 0xCAFEF00D) if kind < 2 else b"\x07" if kind == 2 else b""
    body = cipher(b"\0" + payload) if payload else b""
    out += (struct.pack("<H", len(body)) if flags & 0x40 else b"") + body
    return out + struct.pack("<I", checksum(out, seed))


def unpack(data, leave=0, encrypted=0, size=True, **more):
    def setup(w):
        settings(w, **more)
        p = packet(w, 0, 0, b"earlier")
        w.u8(p + 0xE8, encrypted)
        return [p, stream(w, data), w.alloc(8) if size else 0, leave]
    return setup


GOOD = [wire(k, f, p) for k in range(6) for f in (0, 8, 0x30, 0x70) for p in (b"", b"x", octets(90), octets(900))
        if len(p) < 100 or k == 2]
BAD = [g[:n] for g in GOOD[::7] for n in range(0, min(len(g), 24))] + \
      [bytes(b ^ (i == at) for i, b in enumerate(g)) for g in GOOD[3::9] for at in (0, 2, 5, len(g) - 1)] + \
      [wire(2, 0x70, b"abc", stream_type=9), wire(2, 0x70, b"abc") + wire(2, 0x70, b"second")]
UNPACK = [unpack(d) for d in GOOD + BAD] + [unpack(d, leave=1) for d in GOOD[::5]] + [unpack(GOOD[40], size=False)] + \
         [unpack(g, encryption=False, compression=False) for g in GOOD[::6]]


def decrypt(data, encrypted, key, **more):
    def setup(w):
        settings(w, **more)
        p = packet(w, 2, 0x70, data, key)
        w.u8(p + 0xE8, encrypted)
        return [p]
    return setup


UUID = struct.pack("<IHH4H", 0x01020304, 0x0506, 0x0708, 0x090A, 0x0B0C, 0x0D0E, 0x0F10)

CASES = [c if "fakes" in c else c | {"fakes": MEMORY} for c in [
    {"name": "??0Buffer@rdv@@QEAA@I@Z", "ret": "ptr", "inputs": [
        (lambda w, n=n: [w.write(w.va(POOL), struct.pack("<Q", w.alloc(8))) or w.alloc(b"\xCD" * 32), n]) for n in SIZES]},
    {"name": "??0Buffer@rdv@@QEAA@AEBV01@@Z", "ret": "ptr", "inputs": [
        (lambda w, b=b, n=n: [w.alloc(b"\xCD" * 32), buffer(w, b, size=n)]) for b, n in BUFFERS]},
    {"name": "??1Buffer@rdv@@UEAA@XZ", "ret": "void", "inputs": [on_buffer(b, size=n) for b, n in BUFFERS]},
    {"name": "?AppendData@Buffer@rdv@@QEAA_NPEBXII@Z", "ret": "bool", "inputs": [
        on_buffer(octets(have), lambda w, n=n: w.alloc(octets(n, 1) or b"x"), n, at, size=size)
        for have, size in ((0, 0), (0, 16), (10, 16), (1000, 1024), (1024, 1024), (1100, 2048)) for n in (0, 1, 6, 7, 100, 1500)
        for at in (0xFFFFFFFF, 0, 5, have, have + 9)]},
    {"name": "?Clear@Buffer@rdv@@QEAAXXZ", "ret": "void", "inputs": [on_buffer(b"abc"), on_buffer(b"")]},
    {"name": "??4Buffer@rdv@@QEAAAEAV01@AEBV01@@Z", "ret": "ptr", "inputs": COPIES + [
        lambda w: [buffer(w, b"itself")] * 2]},
    {"name": "??YBuffer@rdv@@QEAAAEAV01@AEBV01@@Z", "ret": "ptr", "inputs": COPIES},
    {"name": "?GetContentPtr@Buffer@rdv@@QEBAPEAEXZ", "ret": "ptr", "inputs": [on_buffer(b"abc"), on_buffer(b"", size=0)]},
    {"name": "?GetContentSize@Buffer@rdv@@QEBAIXZ", "ret": "u32", "inputs": [
        on_buffer(b"abc", size=4, content=n) for n in (0, 3, 4, 5, 0xFFFFFFFF)]},
    {"name": "?GetSize@Buffer@rdv@@QEBAIXZ", "ret": "u32", "inputs": [on_buffer(b"", size=n) for n in SIZES]},
    {"name": "?Resize@Buffer@rdv@@QEAAXI@Z", "ret": "void", "inputs": [
        on_buffer(b, to, size=n) for b, n in BUFFERS[::2] for to in (0, 1, 64, 1024, 1025, 3000)]},
    {"name": "?ComputeCheckSum@Buffer@rdv@@QEAAIII@Z", "ret": "u32", "inputs": [
        on_buffer(octets(n), n - cut, seed, size=2048) for n in SIZES for seed in (0, 0x74736574, 0xFFFFFFFF)
        for cut in (0, 4) if n >= cut]},
    {"name": "?IsCheckSumValid@Buffer@rdv@@QEAA_NII@Z", "ret": "bool", "inputs": [
        on_buffer(octets(n), (checksum(octets(n)[:-4], 77) + off) & 0xFFFFFFFF, 77, size=2048, content=c)
        for n in SIZES for off in (0, 1) for c in (None, 9999)]},

    {"name": "?AppendRaw@ByteStream@rdv@@QEAA_NPEBEI@Z", "ret": "bool", "inputs": [
        on_stream(octets(a), lambda w, n=n: w.alloc(octets(n, 2) or b"x"), n) for a in (0, 10, 1000) for n in (0, 1, 24, 25, 900)]},
    {"name": "?ExtractRaw@ByteStream@rdv@@QEAA_NPEAEI@Z", "ret": "bool", "inputs": [
        on_stream(octets(20), there(40), n, position=at) for n in (0, 1, 19, 20, 21, 40) for at in (0, 1, 19, 20)] + [
        on_stream(octets(4), there(40), 8, size=4, content=12), on_stream(octets(4), there(40), 20, size=4, content=12)]},
    {"name": "?ValidateBufferLimit@ByteStream@rdv@@UEAA_NI@Z", "ret": "bool", "inputs": [
        on_stream(octets(20), n, position=at) for n in (0, 1, 20, 21) for at in (0, 1, 20)]},
    {"name": "?Append@ByteStream@rdv@@QEAA_NPEBEII@Z", "ret": "bool", "inputs": [
        on_stream(b"ab", lambda w: w.alloc(octets(64)), a, b) for a in (1, 2, 4, 8) for b in (0, 1, 5)]},
    {"name": "?Extract@ByteStream@rdv@@QEAA_NPEAEII@Z", "ret": "bool", "inputs": [
        on_stream(octets(10), there(64), a, b) for a in (1, 2, 4, 8) for b in (0, 1, 5)]},
    {"name": "?AppendString@ByteStream@rdv@@QEAA_NPEBDI@Z", "ret": "bool", "inputs": [
        on_stream(b"ab", text("x" * n), limit) for n in (0, 1, 253, 254, 255, 256) for limit in (0, 1, 2, 255, 256, 0xFFFFFFFF)]},
    {"name": "?AppendString@ByteStream@rdv@@QEAA_NPEBDI_K@Z", "ret": "bool", "inputs": [
        on_stream(b"ab", text("x" * 300), limit, n) for n in (0, 1, 254, 255, 300) for limit in (0, 1, 255, 0x20000)]
        + [on_stream(b"", 0, 5, 1), on_stream(b"", lambda w: w.alloc(b"y" * 0x10010), 0x20000, 0xFFFF),
           on_stream(b"", lambda w: w.alloc(b"y" * 0x10010), 0x20000, 0x10000)]},
    {"name": "?ExtractString@ByteStream@rdv@@QEAA_NPEADG@Z", "ret": "bool", "inputs": [
        on_stream(struct.pack("<H", said) + b"x" * (there_ - 1) + b"\0" * bool(there_), there(300), limit)
        for said in (0, 1, 2, 100, 255, 256) for there_ in (0, 1, 100, 256) for limit in (1, 99, 100, 255)]
        + [on_stream(b"", there(16), 9), on_stream(b"\x05", there(16), 9)]},
    {"name": "?SetPosition@ByteStream@rdv@@QEAA_NI@Z", "ret": "bool", "inputs": [
        on_stream(b"abcd", n, size=8, content=c) for n in (0, 3, 4, 5, 8, 9) for c in (4, 12)]},
    {"name": "??6ByteStream@rdv@@QEAAAEAV01@AEB_N@Z", "ret": "ptr", "inputs": [
        on_stream(b"ab", lambda w, v=v: w.alloc(bytes([v])), size=n) for v in (0, 1) for n in (2, 1024)]},
    {"name": "??5ByteStream@rdv@@QEAAAEAV01@AEA_N@Z", "ret": "ptr", "inputs": [
        on_stream(bytes([v]) + b"b", there(1), position=at) for v in (0, 1, 7) for at in (0, 1)]},

    {"name": "?GetBuffer@Message@rdv@@QEAAPEAVBuffer@2@XZ", "ret": "ptr", "inputs": [
        on_stream(octets(n), size=s) for n in (0, 3, 4, 5, 100, 1024) for s in (1024, 2048)]},
    {"name": "?SetSize@Message@rdv@@QEAAXXZ", "ret": "void", "inputs": [
        on_stream(octets(n), size=s, content=c) for n in (0, 3, 4, 5, 100, 1024) for s in (1024, 2048) for c in (None, 5000)]
        + [on_stream(b"", size=0), on_stream(b"ab", size=2)]},
    {"name": "?GetPayloadSize@Message@rdv@@QEBAIXZ", "ret": "u32", "inputs": [
        on_stream(octets(n), content=c) for n in (0, 4, 5, 100) for c in (None, 5000)]},
    {"name": "?AddDataFromMessage@Message@rdv@@QEAAXAEBV12@@Z", "ret": "void", "inputs": [
        on_stream(octets(a), lambda w, b=b: stream(w, octets(b))) for a in (0, 4, 1000) for b in (4, 5, 100, 1024)]},

    {"name": "?PrepareEncryption@RC4Encryption@rdv@@AEAAXXZ", "ret": "void", "inputs": [
        (lambda w, k=k: [rc4(w, k, ready=False)]) for k in (KEY, b"\xFF" * 7, octets(64), b"\0")]},
    {"name": "?KeyHasChanged@RC4Encryption@rdv@@UEAAXXZ", "ret": "void", "inputs": [
        (lambda w, k=k: [rc4(w, k, ready=False)]) for k in (KEY, octets(33))]},
    {"name": "?EncryptDecrypt@RC4Encryption@rdv@@AEAAXPEAEI@Z", "ret": "void", "fakes": CHRONO, "imports": SECTIONS, "inputs": [
        (lambda w, c=c: [rc4(w, **{k: v for k, v in c.items() if k != "data"}), w.alloc(c["data"] or b"x"), len(c["data"])])
        for c in RC4]},
    *({"name": n, "ret": "u32", "fakes": MEMORY | CHRONO, "imports": SECTIONS, "inputs": [run_rc4(second=two, **c) for c in RC4]}
      for n, two in (("?Encrypt@RC4Encryption@rdv@@UEAAIPEAVBuffer@2@@Z", False), ("?Decrypt@RC4Encryption@rdv@@UEAAIPEAVBuffer@2@@Z", False),
                     ("?Encrypt@RC4Encryption@rdv@@UEAAIAEBVBuffer@2@PEAV32@@Z", True),
                     ("?Decrypt@RC4Encryption@rdv@@UEAAIAEBVBuffer@2@PEAV32@@Z", True))),

    {"name": "?IsBundlable@PacketOut@rdv@@QEAA_NXZ", "ret": "bool", "inputs": [
        (lambda w, k=k, b=b: [settings(w, bundling=b) or packet(w, k, 0, None)]) for k in range(8) for b in (0, 1)]},
    {"name": "?Pack@PacketOut@rdv@@QEAA_NPEAVByteStream@2@@Z", "ret": "bool", "fakes": PACKET_FAKES, "inputs": [
        pack(k, f, p, before, key, encryption=e, compression=c, bundling=b)
        for k in range(8) for f in (0x20, 0x70) for p in (None, b"", b"hello", octets(900)) if p is not None or k != 7
        for before, key, e, c, b in ((b"", None, 1, 1, 1), (b"earlier!", None, 1, 1, 0), (b"", b"secret", 1, 0, 1), (b"", None, 0, 0, 0),
                                     (b"", None, 0, 1, 1))]},
    {"name": "?Unpack@PacketIn@rdv@@QEAA_NPEAVByteStream@2@PEAI_N@Z", "ret": "bool", "fakes": PACKET_FAKES, "inputs": UNPACK},
    {"name": "?Decrypt@PacketIn@rdv@@QEAA_NXZ", "ret": "bool", "fakes": PACKET_FAKES, "inputs": [
        decrypt(cipher(b + b"text"), en, key, encryption=e, compression=c) for b in (b"\0", b"\1") for en in (0, 1)
        for key in (None, b"secret") for e in (0, 1) for c in (0, 1)]},

    {"name": "?Add@_Type_quuid@rdv@@SAXPEAVMessage@2@AEBVqUUID@2@@Z", "ret": "void", "inputs": [
        on_stream(octets(n), lambda w: w.alloc(UUID)) for n in (0, 4, 1010)]},
    {"name": "?Extract@_Type_quuid@rdv@@SA_NPEAVMessage@2@PEAVqUUID@2@@Z", "ret": "bool", "inputs": [
        on_stream(UUID + UUID, there(16), position=at) for at in (0, 4, 16)]},
    {"name": "?Extract@_Type_qresult@rdv@@SAXPEAVMessage@2@PEAVqResult@2@@Z", "ret": "void", "inputs": [
        on_stream(struct.pack("<I", v), there(24)) for v in (0x10001, 0x80030065, 0)]},
]]
