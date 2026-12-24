#!/usr/bin/env python3
"""The game's own archives, read by the original's code and by ours: the index, finding files, and what comes out of them.

    python3 tests/differential/real_archive.py <data_win32> [--files 40] [--archives common,patch]

Not one of the cases: the archives aren't in the repository. For each: CNomadArchive's constructor over the whole .fat (so
ReadFatHeader, ReadFat, ReadFatItems and the sort), every part of the result compared, and the index held against
docs/archives.md as Python reads it. Then --files entries, those with both compressions and all sizes up to 256 KB, are
opened and compared byte for byte with the original's, and in size with the .nfo when there is one.
"""
import argparse
import random
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from filefixtures import DEVICE, LOCKS, PRINTF, buffer_file, file_manager, path_id, physical  # noqa: E402
from harness import Machine, World  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OPEN = "?FileOpen@CNomadArchive@@QEAAPEAVIFile@@AEBVCPathID@@@Z"
CONSTRUCT = "??0CNomadArchive@@QEAA@PEBD_NPEAVIFile@@22@Z"
READ_AT = "?ReadFileAt@IFileSystem@@UEAA_N_KHPEAXKPEAK@Z"
NMALLOC = "?NMalloc@CMemMng@@SAPEAXKK@Z"
TEMP = "lzoTempBuffer"
READ_SLOT = 0x10  # IFile::Read in its vtable


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("data", type=Path)
    ap.add_argument("--files", type=int, default=40)
    ap.add_argument("--archives")
    ap.add_argument("--originals", default=ROOT / "originals")
    args = ap.parse_args()
    m = Machine("pc_proto", args.originals)
    names = args.archives.split(",") if args.archives else sorted(p.stem for p in args.data.glob("*.fat"))
    failures = 0
    for name in names:
        fat = (args.data / f"{name}.fat").read_bytes()
        count = struct.unpack_from("<I", fat, 20)[0]
        entries = [struct.unpack_from("<5I", fat, 24 + 20 * i) for i in range(count)]
        nfo = args.data / f"{name}.nfo"
        listed = {}
        if nfo.exists():
            for f in re.finditer(r'<File Path="([^"]*)" Crc="(\d+)".*?SeekPos="(\d+)" UncompressedSize="(\d+)" SizeInArchive="(\d+)"',
                                 nfo.read_text(errors="replace")):
                listed[int(f[2])] = (f[1], int(f[3]), int(f[4]), int(f[5]))
        with open(args.data / f"{name}.dat", "rb") as dat:
            def read_at(r):
                dat.seek(r.arg(1))
                data = dat.read(r.arg(4) & 0xFFFFFFFF)
                r.write(r.arg(3), data)
                r.write(r.arg(5), struct.pack("<I", len(data)))
                return 1

            def malloc(r):
                return r.alloc(min(r.arg(0) & 0xFFFFFFFF, 1 << 20))  # 64 MB for LZO otherwise
            m.use({**DEVICE, READ_AT: read_at, NMALLOC: malloc}, LOCKS, PRINTF)

            def construct(ours):
                w = World(m, ours)
                file_manager(w)
                call = m.recon.exports[CONSTRUCT] if ours else m.vas[CONSTRUCT][0]
                at = w.alloc(bytes(0x108))
                m.call(call, [at, w.cstr(name + ".dat"), 0, buffer_file(w, fat), physical(w, 5, 0, 1 << 40), 0], "ptr")
                return w, at
            made = []
            for ours in (0, 1):
                m.reset()
                w, at = construct(ours)
                if not ours:
                    table, size = struct.unpack("<QI", m.read(at + 0x60, 12))
                    items = [struct.unpack_from("<5I", m.read(table, 20 * size), 20 * i) for i in range(size)]
                    if items != entries:
                        failures += 1
                        print(f"{name}: the index isn't what docs/archives.md says")
                made.append((*m.effects()[:2],))
            if made[0] != made[1]:
                failures += 1
                print(f"{name}: the archives differ")
            rng = random.Random(name)
            small = [e for e in entries if max(e[2] >> 2, e[4] & 0x3FFFFFFF) <= 256 << 10]
            packed, plain = [e for e in small if e[2] >> 2], [e for e in small if not e[2] >> 2]
            chosen = rng.sample(packed, min(len(packed), args.files * 3 // 4)) + rng.sample(plain, min(len(plain), args.files // 4))
            bad = total = wrong = 0
            for e in chosen:
                key, out = e[0] << 32 | e[1], []
                for ours in (0, 1):
                    m.reset()
                    w, at = construct(ours)
                    w.u64(m.vas[TEMP][0], 0)
                    call = m.recon.exports[OPEN] if ours else m.vas[OPEN][0]
                    f = m.call(call, [at, w.alloc(struct.pack("<Q", key))], "ptr")
                    data = None
                    if f:
                        n = e[2] >> 2 or e[4] & 0x3FFFFFFF
                        to = w.alloc(n + 1)
                        slot = m.u64(m.u64(f) + READ_SLOT)
                        got = m.call(slot, [f, to, n + 1], "u32")
                        data = m.read(to, got)
                    out.append(data)
                n = e[2] >> 2 or e[4] & 0x3FFFFFFF
                bad += out[0] is None or out[0] != out[1]
                wrong += out[0] is not None and len(out[0]) != n
                if key in listed:
                    path, seek, size, stored = listed[key]
                    wrong += path_id(path.encode("latin1", "replace")) != key or n not in (size, stored)
                    wrong += seek != e[3] << 2 | e[4] >> 30
                total += n
            failures += bad + wrong
            print(f"{name}: {count} entries, {len(chosen)} files opened ({len([e for e in chosen if e[2] >> 2])} compressed), "
                  f"{total} bytes, {bad} differ, {wrong} not as listed")
    m.reset()
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
