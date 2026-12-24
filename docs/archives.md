# Archives (.fat / .dat)

Data sits in `data_win32/*.dat`, indexed by a `.fat` of the same name. The game never stores a path: a file is found by
`CPathID`, which is `CreateCRC64NoCase(path)` (`src/code/core/basic/crc.cpp`) on the full path as
`CFileManager::FormatPath` leaves it: lower case, single backslashes.

Checked on the PC prototype, whose `.nfo` files list every path: all 82,363 files of `common`, `patch`, `installpkg` and
`shadersobj` hash to their entry.

The rest is what `CNomadArchive` (`src/code/core/file/archive.cpp`) reads and writes.

## .fat, version 9

Little-endian 32-bit numbers unless said otherwise.

| Part | Contents |
|---|---|
| Header | `2TAF` (0x46415432); version; platform in the low 8 bits and compression version above; number of files in the sub-indices; number of sub-indices |
| Main index | count, then 20-byte entries sorted by hash |
| Shadow list | count, then 16-byte items: 64-bit position, 64-bit hash. What it is for isn't settled |
| Free blocks | count, then 16-byte items: 64-bit position, 64-bit size |
| Sub-indices | each a count, then entries as in the main index |

The two empty lists are the 8 bytes that follow the entries in an ordinary archive.

An entry is five 32-bit numbers:

| Number | Contents |
|---|---|
| 0 | hash, high half |
| 1 | hash, low half |
| 2 | uncompressed size << 2, compression type in the low 2 bits |
| 3 | position in the .dat >> 2 |
| 4 | low 2 bits of the position << 30, size in the .dat in the low 30 bits |

So a position has 34 bits (16 GB), and both sizes 30 (1 GB). An uncompressed size of 0 means the entry is stored as it is.

All eleven archives of the PC prototype are version 9 with platform and compression version 0x301 or, for the sound archives, 0;
every packed entry is LZO1X, and none has sub-indices, a shadow list or free blocks. `tests/differential/real_archive.py
<data_win32>` reads them with the original's code and with ours and compares the whole index and a sample of files.

- **Compression types**: 0 LZMA (`LZMA_DecompressInPlace`), 1 LZO1X, 2 zlib in Sony's Edge segments
  (`EdgeZlib_DecompressInPlace`; the format is described at `DecompressEdgeZlib` in `src/code/core/basic/decompress.cpp`). An entry is packed as one piece and unpacked whole when it is opened, in place: the
  packed bytes are read to the end of the buffer. An entry whose packed size is above its uncompressed size doesn't open.
- **Platforms**: 1 PC, 2 Xbox 360, 3 PS3, 4 PS4, 5 Xbox One. The entries, not the counts, are big-endian for 2 and 3.
  With platform 0, entries count as not compressed.
- **Compression versions** that load: PC 0 to 3, Xbox 360 and PS3 1 to 4, PS4 and Xbox One 0 to 1, others 0. Anything else
  leaves the archive open but empty, without an error.

Older versions, 2 to 8, still load. The header lacks the sub-index counts before 9 and the platform before 3; there are no
free blocks before 7. Entries with their old layouts: version 7 {u64 hash, u32 size and type, u32 unused, u64 position and
size}; 5 {u32 hash, u32 size and type, u64}; up to 4 {u32 hash, u32 unused, u64, u32 size and type, u32 unused}, and before
4 the size and type are ignored. The u64 is numbers 3 and 4 above.

## Finding a file

`CFileManager` keeps the archives sorted by priority, and the first one with the hash wins. Files
not in an archive come from the data directory. A path with a colon or two leading backslashes goes straight to disk.

An archive opened read-only with sub-indices leaves them out of its main index: the game hands them in one at a time, with
the part of the world they belong to (`AddSubFat`; the data is a count and entries). Opened for
writing, or with `ms_disableSubFat` set, they are merged into the main index.

## Compressed files (CCompressedFile)

A separate format, used by the map editor's documents: a file in blocks that are unpacked one at a time.

    u32 offset of the block table, from the file's start
    the packed blocks
    u32 count (below 0x4000), then {u32 uncompressed offset, u32 packed offset} for each block

The last table entry is the end of the data. The top bit of a packed offset says zlib, otherwise the block is LZO1X; the
game writes zlib only. Block size is the caller's and isn't stored.
