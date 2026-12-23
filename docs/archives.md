# Archives (.fat / .dat)

Data sits in `data_win32/*.dat`, indexed by a `.fat` of the same name. The game never stores a path: a file is found by
`CPathID`, which is `CreateCRC64NoCase(path)` (`src/code/core/basic/crc.cpp`) on the full path with backslashes.

Checked on the PC prototype, whose `.nfo` files list every path: all 82,363 files of `common`, `patch`, `installpkg` and
`shadersobj` hash to their entry.

`.fat`, version 9, little-endian: `2TAF`, version, 12 bytes (not decoded), entry count, then 20-byte entries sorted by
hash. An entry starts with the hash, high dword first; the other 12 bytes pack the sizes, the offset and the
compression, and are read by `CNomadArchive` (`code/core/file/archive.cpp`), not yet reconstructed. 8 more bytes follow the entries.
