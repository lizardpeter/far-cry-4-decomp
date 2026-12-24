"""P0121: messages that end early. P0110: a payload of the network that says it isn't compressed. With MTU 1000, the only one the game was seen to set, no
datagram is large enough to overflow the original's buffer."""
import struct

import test_rdv_wire as wire
from session import Session

ROOM = 1024  # what CompressionAlgorithm::Decompress gives the output
NAME = "?DecompressImpl@ZLibCompression@rdv@@EEAA?AW4DecompressStatus@CompressionAlgorithm@2@AEBVBuffer@2@PEAV52@@Z"
FAKES = {"?Allocate@?$FixedSizeMemoryPool@$0EAA@$0CA@@rdv@@QEAAPEAXXZ": lambda r: r.alloc(ROOM),
         "?Free@?$FixedSizeMemoryPool@$0EAA@$0CA@@rdv@@QEAAXPEAX@Z": lambda r: 0,
         "?EalMemAlloc@@YAPEAXKKKH@Z": lambda r: r.alloc(r.arg(0) & 0xFFFFFFFF),
         "?DoFree@CMemMngPrivate@@YAXPEAX@Z": lambda r: 0}


def buffer(w, data, content, size):
    return w.alloc(struct.pack("<QQQII", 0, 1, data, content, size))


def scene(payload):
    def make(w):
        make.block = w.alloc(b"\xAA" * ROOM)
        make.behind = w.alloc(b"\xBB" * 0x2000)
        make.out = buffer(w, make.block, 0, ROOM)
        return [w.alloc(bytes(0xD0)), buffer(w, w.alloc(payload + b"\xEE" * 8), len(payload), len(payload)), make.out]
    return make


def stored(n):
    return b"\0" + bytes((i * 7 + 3) & 0xFF for i in range(n))


def check(call):
    with Session(call) as s:
        for n in (1024, 1025, 1026, 1400, 5000):
            s.m.reset()
            make = scene(stored(n))
            assert s.run(NAME, make(s.w), "u32") == 0, f"{n} bytes are refused"
            data, content, size = struct.unpack("<QII", s.m.read(make.out + 0x10, 16))
            assert content == n <= size, f"{n} bytes in a buffer of {size}"
            assert s.m.read(data, n) == stored(n)[1:], f"{n} bytes aren't what was sent"
            assert s.m.read(make.behind, 0x2000) == b"\xBB" * 0x2000, f"{n} bytes run over the end of the buffer"
        s.m.reset()
        assert s.run(NAME, scene(b"")(s.w), "u32") == 1, "a payload without a first byte isn't refused"


EXTRACT = "?ExtractRaw@ByteStream@rdv@@QEAA_NPEAEI@Z"


def early_end(call):
    with Session(call) as s:
        for content, position, size, want in ((10, 2, 8, None), (10, 4, 8, bytes(8)), (10, 10, 4, bytes(4)), (10, 9, 2, bytes(2)),
                                              (10, 12, 4, bytes(4)), (10, 500, 1, b"\0"), (0, 0, 1, b"\0")):
            s.m.reset()
            data = bytes(range(1, content + 1))
            out = s.w.alloc(b"\xCD" * 16)
            ok = s.run(EXTRACT, [wire.stream(s.w, data, position), out, size], "bool")
            assert ok == (want is None), f"{size} bytes at {position} of {content}: {ok}"
            assert s.m.read(out, 16) == (data[position:position + size] if want is None else want).ljust(16, b"\xCD")
        s.m.reset()
        out = s.w.alloc(b"\xCD" * 32)  # what isn't a single value is only written as far as there is data
        assert not s.run(EXTRACT, [wire.stream(s.w, b"abc", 0), out, 0xFFFFFFFF], "bool")
        assert s.m.read(out, 32) == b"abc".ljust(32, b"\xCD")


faithful = next(c for c in wire.CASES if c["name"] == EXTRACT)
ENOUGH = [wire.on_stream(wire.octets(20), wire.there(40), n, position=at) for n, at in ((0, 0), (1, 0), (1, 19), (19, 1), (20, 0), (0, 20))]
CASES = [{**faithful, "same": ENOUGH, "check": early_end}, {"name": NAME, "ret": "u32", "fakes": FAKES, "check": check,
          "same": [scene(stored(n)) for n in (0, 1, 7, 500, 999, 1023, 1024)]}]
