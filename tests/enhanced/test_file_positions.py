"""P0119: positions in files, and parts of archives that aren't loaded"""
import struct

import filefixtures as fx
import test_core_file_archive as archives
import test_core_file_file as files
from session import Session

SEEK = "UEAA_J_JW4ESeekMoveMode@IFileSystem@@@Z"
READ = "UEAAKPEAXK@Z"
CUR, END, BEGIN = 0, 1, 2
CASES = []


def original(name, module=files):
    return next(c for c in module.CASES if c["name"] == name)


def case(name, check, same, module=files, **more):
    CASES.append({**original(name, module), "same": same, "check": check, **more})


def behind_the_end(name, make):
    def check(call):
        with Session(call) as s:
            for offset, n, want in ((100, 10, 0), (101, 10, 0), (5000, 0xFFFFFFFF, 0), (2**33, 10, 0), (2**64 - 5, 10, 0), (95, 10, 5), (0, 0xFFFFFFFF, 100)):
                s.m.reset()
                f = make(s.w)
                s.w.u64(f + 0x18, offset)
                out = s.w.alloc(b"\xEE" * 200)
                got = s.run(name, [f, out, n], "u32")
                assert got == want, f"{got} bytes read at {offset} of 100"
                assert s.m.read(out, 200) == files.TEXT[offset:][:want] + b"\xEE" * (200 - want)
                assert s.m.u64(f + 0x18) == offset + want
    return check


INSIDE = [lambda w, n=n, o=o: fx.stream_file(w, files.TEXT[:n], o) for n, o in ((0, 0), (100, 0), (100, 40), (100, 100))]
for cls, makers, tail in (("CMemoryStreamFile", INSIDE, b""), ("CMemoryFile", files.MEMORY[:10], struct.pack("<QII", 0, 1, 0))):
    name = f"?Read@{cls}@@{READ}"
    case(name, behind_the_end(name, lambda w, cls=cls, tail=tail: fx.stream_file(w, files.TEXT[:100], 0, None, cls, tail)),
         [(lambda w, m=m, n=n: [m(w), w.alloc(bytes(400)), n]) for m in makers for n in (0, 1, 60)])


def physical(call):
    with Session(call) as s:
        for pos, size, distance, mode, moves in ((40, 100, 60, END, True), (40, 100, -60, END, False), (100, 100, 0, END, False), (0, 100, 100, END, True),
                                                 (40, 100, 0, CUR, False), (40, 100, 5, CUR, True), (40, 100, 40, BEGIN, False), (40, 100, 0, BEGIN, True)):
            s.m.reset()
            f = fx.physical(s.w, 5, pos, size)
            got = s.run(PHYSICAL, [f, distance, mode], "u64")
            asked = [c for c in s.m.calls if c[0] == "SetFilePointer"]
            assert bool(asked) == moves, f"from {pos} of {size} by {distance}, mode {mode}: {asked}"
            assert got == s.m.u64(f + 0x10) and (moves or got == pos)


PHYSICAL = f"?Seek@CPhysicalFile@@{SEEK}"
case(PHYSICAL, physical, [(lambda w, m=m, d=d, mode=mode: [m(w), d, mode]) for m in files.PHYSICAL[:6] for d, mode in ((0, CUR), (7, CUR), (0, BEGIN), (50, BEGIN), (0, END))])


def appended(call):
    """Patch the size at the start of a file, go back to its end, write on"""
    results = []
    with Session(call) as s:
        for is_original in (False, True):
            s.m.reset()
            under = fx.buffer_file(s.w, b"head", 4, capacity=400)
            w = s.w.alloc(struct.pack("<QB7xQQIIQ", fx.vtable(s.w, "CSequentialWriter"), 1, under, 4, 0, 64, s.w.alloc(bytes(64))))

            def write(text):
                s.run(f"?Write@CSequentialWriter@@UEAAKPEBXK@Z", [w, s.w.alloc(text), len(text)], "u32", original=True)

            def seek(distance, mode):
                return s.run(WRITER, [w, distance, mode], "u64", original=is_original)
            write(b" body")
            assert seek(0, END) == 9
            assert seek(0, BEGIN) == 0
            write(b"HE")
            at = seek(0, END)
            write(b" tail")
            seek(0, BEGIN)
            size = s.m.u64(under + 0x18)
            results.append((at, bytes(s.m.read(s.m.u64(under + 8), size))))
    assert results[0] == (9, b"HEad body tail"), results[0]
    assert results[1][1] != results[0][1], "the original should write into the middle"


WRITER = f"?Seek@CSequentialWriter@@{SEEK}"
case(WRITER, appended, [(lambda w, m=m, mode=mode: [m(w), 0, mode]) for m in files.WRITERS for mode in (CUR, END)])


def not_loaded(call):
    with Session(call) as s:
        for item in (archives.sub_fat(sub, k, 0) for sub in ((), archives.SUBS[:1], archives.SUBS, archives.SUBS * 3) for k in (5, 6, 7)):
            s.m.reset()
            args = item(s.w)
            rows, count = struct.unpack("<QI", s.m.read(args[0], 12))
            keys = [s.m.u64(rows + 24 * i) for i in range(count)]
            key = s.m.u64(args[1])
            before = s.m.read(rows, 24 * count) if count else b""
            s.run(REMOVE, args[:2])
            left = struct.unpack("<QI", s.m.read(args[0], 12))[1]
            assert left == count - (key in keys), f"{left} parts left of {count}"
            assert key in keys or not count or s.m.read(rows, 24 * count) == before


REMOVE = "?RemoveSubFat@CNomadArchive@@QEAAXAEBVCPathID@@@Z"
LOADED = [archives.sub_fat(s, k, 0) for s in (archives.SUBS[:1], archives.SUBS, archives.SUBS * 3) for k in (5, 6)
          if k in [row[0] for row in s]]
case(REMOVE, not_loaded, LOADED, archives, observe={})  # ours takes the lock twice
