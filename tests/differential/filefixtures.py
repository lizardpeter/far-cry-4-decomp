"""Files and a file system for the tests of code/core/file: engine objects laid out by hand, over fakes of the OS."""
import struct
import zlib

FS = "@CNativeFileSystem@@UEAA"
MAIN_FS = "?ms_mainInstance@IFileSystem@@0PEAV1@EA"
FILE_MANAGER = "?ms_instance@CFileManager@@1PEAV1@EA"
NOMAD_PATH = "?ms_instance@CNomadPath@@1PEAV1@EA"
LOCKS = {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": 1, "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": 1}


def log(r, *what):
    r.m.calls.append(what)


def _read(r, handle, out, size, read):
    """Handle 6 fails, handle 7 reads short, the others give bytes that depend on the size."""
    if handle == 6:
        return 0
    n = size // 2 if handle == 7 else size
    r.write(out, bytes((i * 7 + size) & 0xFF for i in range(n)))
    r.write(read, struct.pack("<I", n))
    return 1


def read_file(r):
    log(r, "ReadFile", r.i32(1), r.arg(3) & 0xFFFFFFFF)
    return _read(r, r.i32(1), r.arg(2), r.arg(3) & 0xFFFFFFFF, r.arg(4))


def read_file_at(r):
    log(r, "ReadFileAt", r.arg(1), r.i32(2), r.arg(4) & 0xFFFFFFFF)
    return _read(r, r.i32(2), r.arg(3), r.arg(4) & 0xFFFFFFFF, r.arg(5))


def _write(r, handle, data, size, written):
    log(r, "bytes", bytes(r.read(data, size)))
    if handle == 6:
        return 0
    r.write(written, struct.pack("<I", size // 2 if handle == 7 else size))
    return 1


def write_file(r):
    log(r, "WriteFile", r.i32(1))
    return _write(r, r.i32(1), r.arg(2), r.arg(3) & 0xFFFFFFFF, r.arg(4))


def write_file_at(r):
    log(r, "WriteFileAt", r.arg(1), r.i32(2))
    return _write(r, r.i32(2), r.arg(3), r.arg(4) & 0xFFFFFFFF, r.arg(5))


def one(name, result, count=2):
    def fake(r):
        log(r, name, *(r.arg(i) for i in range(1, count)))
        return result(r) if callable(result) else result
    return fake


def open_create(r):
    name = r.cstr(1)
    log(r, "OpenCreateFile", name, r.arg(2) & 0xFFFFFFFF)
    return 0xFFFFFFFF if b"missing" in name else 40 + len(name)


def by_name(what, result):
    def fake(r):
        log(r, what, r.cstr(1))
        return result(r, r.cstr(1))
    return fake


def file_time(r, name):
    if b"missing" in name:
        return 0
    r.write(r.arg(2), struct.pack("<Q", 0x1D0000000 + len(name)))
    return 1


def file_info(r, name):
    if b"missing" in name:
        return 0
    r.write(r.arg(2), struct.pack("<QQ", 5, 0x100000000 + len(name)))
    return 1


# The rest of CNativeFileSystem (MakeFullPath, ConvertPath, ...) runs as it is.
DEVICE = {
    f"?ReadFile{FS}_NHPEAXKPEAK@Z": read_file,
    "?ReadFileAt@IFileSystem@@UEAA_N_KHPEAXKPEAK@Z": read_file_at,
    f"?WriteFile{FS}_NHPEBXKPEAK@Z": write_file,
    "?WriteFileAt@IFileSystem@@UEAA_N_KHPEBXKPEAK@Z": write_file_at,
    f"?ReadError{FS}XH@Z": one("ReadError", 0),
    f"?CloseFile{FS}XH@Z": one("CloseFile", 0),
    f"?SetFilePointer{FS}_JH_JW4ESeekMoveMode@IFileSystem@@@Z":
        one("SetFilePointer", lambda r: r.arg(2) + 0x1000 * (r.arg(3) & 3), 3),
    f"?SetEndOfFile{FS}_NH@Z": one("SetEndOfFile", lambda r: int(r.i32(1) != 6)),
    f"?GetFileSize{FS}_KH@Z": one("GetFileSize", lambda r: 1000 * r.i32(1)),
    f"?OpenCreateFile{FS}HPEBDK@Z": open_create,
    f"?FileExist{FS}_NPEBD@Z": by_name("FileExist", lambda r, n: int(b"missing" not in n)),
    f"?GetFileTime{FS}_NPEBDAEA_K@Z": by_name("GetFileTime", file_time),
    f"?GetFileInfo{FS}_NPEBDAEAUSFileInfo@IFileSystem@@@Z": by_name("GetFileInfo", file_info),
}


def realloc(r):
    log(r, "NRealloc", r.arg(1) & 0xFFFFFFFF)
    old, new = r.arg(0), r.alloc(r.arg(1) & 0xFFFFFFFF)
    r.write(new, r.read(old, min(r.m.sizes[old], r.arg(1) & 0xFFFFFFFF)))
    r.m.free(old)
    return new


def filled(kind, args):
    def alloc(r):
        log(r, kind, *(r.arg(i) & 0xFFFFFFFF for i in range(args)))
        n = r.arg(0) & 0xFFFFFFFF
        va = r.alloc(n)
        r.write(va, b"\xCC" * n)
        return va
    return alloc


# New blocks hold what an uninitialised local does (0xCC), for objects copied from one with their padding.
FILLED = {"?NMalloc@CMemMng@@SAPEAXKK@Z": filled("NMalloc", 2), "?FrameAlloc@CMemMng@@SAPEAXI@Z": filled("FrameAlloc", 1)}
REALLOC = {"?NRealloc@CMemMng@@SAPEAXPEAXKK@Z": realloc}


def formatted(r, fmt, args):
    """printf's %s, all that is used here. args: the address of the i-th argument's slot."""
    parts = fmt.split(b"%s")
    assert not any(b"%" in p for p in parts), fmt
    texts = [r.m.cstr(args(i)) if args(i) else b"(null)" for i in range(len(parts) - 1)] + [b""]
    return b"".join(p + t for p, t in zip(parts, texts))


def sprintf(r):
    out = formatted(r, r.cstr(1), lambda i: r.arg(2 + i))
    r.write(r.arg(0), out + b"\0")
    return len(out)


def vsnprintf(r):
    out, size = formatted(r, r.cstr(2), lambda i: r.m.u64(r.arg(3) + 8 * i)), r.arg(1)
    r.write(r.arg(0), (out + b"\0")[:size])
    return len(out) if len(out) <= size else 2**64 - 1


def vscprintf(r):
    return len(formatted(r, r.cstr(0), lambda i: r.m.u64(r.arg(1) + 8 * i)))


PRINTF = {"sprintf": sprintf, "_vsnprintf": vsnprintf, "_vscprintf": vscprintf}
# what zlib asks of the C runtime
CRT_HEAP = {"malloc": lambda r: r.alloc(r.arg(0)), "calloc": lambda r: r.alloc(r.arg(0) * r.arg(1)),
            "free": lambda r: r.m.free(r.arg(0))}


def vtable(w, cls):
    return w.va(f"??_7{cls}@@6B@")


def file_system(w):
    fs = w.alloc(struct.pack("<Q", vtable(w, "CNativeFileSystem")))
    w.u64(w.va(MAIN_FS), fs)
    return fs


def lock(w):
    return struct.pack("<Q", 0) + bytes(40)


def file_manager(w, archives=(), callback=0):
    """The global CFileManager over (priority, archive) pairs. The padding is what the original leaves in it."""
    rows = [struct.pack("<iIQ", p, 0xCCCCCCCC, a) for p, a in archives]
    room = w.alloc(b"".join(rows) + b"\xCC" * 16) if rows else 0  # for one more
    fm = w.alloc(struct.pack("<QQQII", vtable(w, "CFileManager"), callback, room, len(rows), len(rows) + 1 << 6 if rows else 0)
                 + lock(w))
    w.u64(w.va(FILE_MANAGER), fm)
    return fm


def nomad_path(w, data=b"D:\\game\\data_win32\\"):
    p = w.alloc(struct.pack("<QQQQ", 0, 0, 0, w.string(data)) + bytes(0x58))
    w.u64(w.va(NOMAD_PATH), p)
    return p


def physical(w, handle=5, pos=0, size=2**64 - 1):
    return w.alloc(struct.pack("<QiIQQQQ", vtable(w, "CPhysicalFile"), handle, 0, pos, size, file_system(w), 0))


def buffer_file(w, data, offset=0, access=3, capacity=None, ownership=0, grow=0):
    """A CMemoryBufferFile holding `data`: the stand-in for any other file."""
    capacity = len(data) if capacity is None else capacity
    buf = w.alloc(data + bytes(capacity - len(data)))
    return w.alloc(struct.pack("<QQQQQQII", vtable(w, "CMemoryBufferFile"), buf, capacity, len(data), grow, offset,
                               ownership, access))


def stream_file(w, data, offset=0, capacity=None, cls="CMemoryStreamFile", tail=b""):
    items = [bytes([b]) for b in data]
    return w.alloc(struct.pack("<Q", vtable(w, cls)) + w.vector(items, capacity) + struct.pack("<Q", offset) + tail)


def lzo(data):
    """LZO1X with literals only."""
    out = b""
    if data:
        assert 4 <= len(data) <= 238
        out = bytes([17 + len(data)]) + data
    return out + b"\x11\0\0"


def compressed(blocks, prefix=b"", table=None):
    """A CCompressedFile's bytes. blocks: (packer, data) with packer "z", "l" or bytes to store as LZO."""
    body, entries, offset = b"", [], 0
    for kind, data in blocks:
        packed = zlib.compress(data) if kind == "z" else lzo(data) if kind == "l" else kind
        entries.append((offset, 4 + len(body) | (0x80000000 if kind == "z" else 0)))
        body += packed
        offset += len(data)
    entries.append((offset, 4 + len(body) | 0x80000000))
    entries = entries if table is None else table(entries)
    return (prefix + struct.pack("<I", 4 + len(body)) + body + struct.pack("<I", len(entries))
            + b"".join(struct.pack("<II", *e) for e in entries))


# --- archives
FAT_MAGIC, ITEM, VEC = 0x46415432, struct.Struct("<IIIII"), "VNoLock@@U?$ndVectorTracker@$0CA@$04$0BK@@@$0A@@@"


def item(crc, seek=0, size=0, uncompressed=0, kind=0):
    """A CFatItem's 20 bytes."""
    return ITEM.pack(crc >> 32, crc & 0xFFFFFFFF, uncompressed << 2 | kind, seek >> 2, (seek & 3) << 30 | size)


def path_id(path):
    """CPathID of a path already in the form it is hashed in."""
    crc = 0
    for b in path:
        crc ^= b
        for _ in range(8):
            crc = crc >> 1 ^ (0xD800000000000000 if crc & 1 else 0)
    return crc


def fat_items(entries):
    return sorted((item(*e) for e in entries), key=lambda b: struct.unpack_from("<II", b))


def archive(w, entries=(), name=b"common.dat", dat=None, sub=(), use_sub=None, nfo=(), free=(), shadow=(), header=None,
            fat_file=0, nfo_file=0, owner=1, junk=0):
    """A CNomadArchive. entries: item()'s arguments; sub: (id, entries) pairs; nfo: (crc, name, time)."""
    subs = [struct.pack("<QQII", i, w.alloc(b"".join(fat_items(e)) + bytes(20)), len(e), 0) for i, e in sub]
    names = [struct.pack("<QQQ", w.string(n), c, t) for c, n, t in sorted(nfo)]
    use_sub = bool(sub) if use_sub is None else use_sub
    header = header or (9, 0, 1, 2, 0, len(sub))
    dat = buffer_file(w, b"") if dat is None else dat
    return w.alloc(b"".join((
        w.vector(subs, None), lock(w), struct.pack("<QQQ", dat, fat_file, nfo_file),
        struct.pack("<Q", w.string(name)), w.vector(fat_items(entries), None), w.vector(names, None),
        w.vector([struct.pack("<QQ", *f) for f in free], None),
        struct.pack("<QBBBx", 0x1D0, owner, 0, 1), struct.pack("<IBBxxIII", *header), struct.pack("<B7x", use_sub),
        struct.pack("<Q", 0), lock(w), w.vector([struct.pack("<QQ", *s) for s in shadow], None), bytes(8))))


def fat(items=b"", version=9, platform=1, compression=2, subs=(), shadow=(), free=(), magic=FAT_MAGIC, count=None,
        size=20):
    """A .fat file."""
    out = struct.pack("<II", magic, version)
    if version >= 3:
        out += struct.pack("<I", platform | compression << 8)
    if version >= 9:
        out += struct.pack("<II", 17, len(subs))
    out += struct.pack("<I", len(items) // size if count is None else count) + items
    out += struct.pack("<I", len(shadow)) + b"".join(struct.pack("<QQ", *s) for s in shadow)
    if version >= 7:
        out += struct.pack("<I", len(free)) + b"".join(struct.pack("<QQ", *f) for f in free)
    for s in subs:
        out += struct.pack("<I", len(s) // size) + s
    return out
