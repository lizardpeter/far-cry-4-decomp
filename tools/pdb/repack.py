#!/usr/bin/env python3
"""Rewrite a PDB's MSF container with 4096-byte blocks, stream contents unchanged.

    python3 tools/pdb/repack.py <in.pdb> <out.pdb>

The Xbox 360 PDBs are 360-466 MB with 1024-byte blocks, so their stream directory needs more than one block of block
numbers. The format allows that; LLVM's reader does not ("Too many directory blocks"), so llvm-pdbutil can't open the
originals. Only the container changes: every stream has the same number, length and bytes (re-read and compared after
writing). Deterministic. The repacked file is a working copy, never stored or committed; hashes in target.toml are
always the original's.
"""
import mmap
import struct
import sys

MAGIC = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"
NEW = 4096
NIL = 0xFFFFFFFF


class Msf:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.d = mmap.mmap(self.f.fileno(), 0, access=mmap.ACCESS_READ)
        if self.d[:32] != MAGIC:
            raise ValueError(f"{path}: not an MSF 7.00 file")
        self.bs, _, self.blocks, self.dir_bytes, _ = struct.unpack_from("<5I", self.d, 32)
        n_dir = self.count(self.dir_bytes)
        n_map = self.count(4 * n_dir)
        maps = struct.unpack_from(f"<{n_map}I", self.d, 52)
        dir_blocks = struct.unpack(f"<{n_dir}I", b"".join(self.block(b) for b in maps)[:4 * n_dir])
        directory = b"".join(self.block(b) for b in dir_blocks)[:self.dir_bytes]
        n = struct.unpack_from("<I", directory)[0]
        self.sizes = struct.unpack_from(f"<{n}I", directory, 4)
        pos, self.lists = 4 + 4 * n, []
        for size in self.sizes:
            c = 0 if size == NIL else self.count(size)
            self.lists.append(struct.unpack_from(f"<{c}I", directory, pos))
            pos += 4 * c

    def count(self, size):
        return (size + self.bs - 1) // self.bs

    def block(self, b):
        return self.d[b * self.bs:(b + 1) * self.bs]

    def stream(self, i):
        """The stream's bytes in pieces of one block."""
        left = 0 if self.sizes[i] == NIL else self.sizes[i]
        for b in self.lists[i]:
            yield self.block(b)[:left]
            left -= min(left, self.bs)


def repack(src, dst):
    m = Msf(src)
    with open(dst, "wb") as out:
        nxt = 3  # 0: header, 1 and 2: the two free block maps

        def put(pieces):
            """Write one stream; returns its block numbers. Blocks 1 and 2 of every 4096 are free block maps."""
            nonlocal nxt
            used, buf = [], bytearray()

            def flush(data):
                nonlocal nxt
                while nxt % NEW in (1, 2):
                    nxt += 1
                out.seek(nxt * NEW)
                out.write(data.ljust(NEW, b"\0"))
                used.append(nxt)
                nxt += 1
            for p in pieces:
                buf += p
                while len(buf) >= NEW:
                    flush(bytes(buf[:NEW]))
                    del buf[:NEW]
            if buf:
                flush(bytes(buf))
            return used

        lists = [put(m.stream(i)) for i in range(len(m.sizes))]
        directory = struct.pack(f"<{1 + len(m.sizes)}I", len(m.sizes), *m.sizes) + b"".join(
            struct.pack(f"<{len(x)}I", *x) for x in lists)
        dir_blocks = put([directory])
        if 4 * len(dir_blocks) > NEW:
            raise ValueError("directory still needs more than one block of block numbers")
        block_map = put([struct.pack(f"<{len(dir_blocks)}I", *dir_blocks)])
        while nxt % NEW in (1, 2):
            nxt += 1
        for start in range(0, nxt, NEW):  # no free blocks: both maps all zero
            for k in (1, 2):
                if start + k < nxt:
                    out.seek((start + k) * NEW)
                    out.write(bytes(NEW))
        out.seek(0)
        out.write((MAGIC + struct.pack("<6I", NEW, 1, nxt, len(directory), 0, block_map[0])).ljust(NEW, b"\0"))
        out.truncate(nxt * NEW)
    n = Msf(dst)
    if n.sizes != m.sizes:
        raise ValueError("stream sizes changed")
    for i in range(len(m.sizes)):
        if b"".join(m.stream(i)) != b"".join(n.stream(i)):
            raise ValueError(f"stream {i} changed")
    print(f"{dst}: {len(m.sizes)} streams, block size {m.bs} -> {NEW}, contents identical")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    repack(sys.argv[1], sys.argv[2])
