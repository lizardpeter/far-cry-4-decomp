# Open-source libraries in FC64.dll

What the PC prototype links in from others, by the texts, tables and functions in it. Knowing the exact version lets us use
the library's own source instead of reconstructing it. **Equal**: the published source is in `src/external/` and its functions
behave as the original's in the differential tests. **Confirmed**: the library's own version text. **Narrowed**: from what is
there and what isn't; the reason is given, and it has to be compared function by function before its source is trusted.

Functions are those the MAP gives to the library or, for code compiled into the game's own objects, to its source files.
The linker drops what isn't used and folds identical functions, so the counts are below the libraries' own.

| Library | Version | Functions | Used by | Licence |
|---|---|---:|---|---|
| OpenSSL | 1.0.1g, confirmed | 2,442 | libcurl, the online libraries | OpenSSL and SSLeay (advertising clause) |
| libcurl | 7.34.0, narrowed | 401 | the online libraries | MIT-like (curl) |
| Lua | 5.1.2 or 5.1.3, narrowed; changed | 178 | the script engine | MIT |
| libpng | 1.2.15, equal | 186 | screenshots, custom map pictures | libpng |
| zlib | 1.2.3, equal | 48 | libpng, `CCompressedFile`, Edge zlib | zlib |
| zlib | 1.2.5, equal | 45 | Quazal's RendezVous (`quazal_` names) | zlib |
| zlib | 1.2.1, confirmed | in `gear_core_win64` | Gear's core (`G4::Private`) | zlib |
| LZO | 2.02, confirmed; three copies | 18 in Gear's | `LZO_DecompressInPlace`, Gear, G4 | GPL 2, or bought |
| LZMA | SDK with `LzmaDec`, own wrapper | 2 | archives (type 0) | public domain |
| Expat | 1.95.1 to 1.95.3, narrowed; changed | 12 | `XmlParser` | MIT |
| Speex | 1.2 beta, narrowed | 131 | voice chat | BSD, 3 clauses |
| MiniUPnPc | 1.4, confirmed | 42 | Quazal's OnlineCore | BSD, 3 clauses |
| cJSON | 19 August 2013, equal; changed | 37 | UbiServices, the game's `JsonNode` | MIT |
| ucpp | unknown | 10 | not known: the call graph has no caller | BSD, 3 clauses |
| jpgd, jpge | unknown | 132 | JPEG pictures | public domain |
| DirectXTex | unknown | 30 | textures | Microsoft's; MIT since 2015 |

## In the build

`src/external/<library>/` holds the files as published, with the licence, and a `build.toml` that says where they are from, how to
compile them and what they are called in the MAP. Only permissive licences: no LZO (GPL), no OpenSSL. What the original's authors
changed is a patch beside them (`changes.patch`), applied to a copy when building. `tools/external.py` does the work
for `tools/build_recon.py` and describes the settings; `python3 tools/external.py verify` downloads the archives and compares every
file. The C runtime's headers for them are in `include/crt/`.

A name that the MAP has more than once (two zlibs, `flush_pending`) is exported as `zlib-1.2.3/deflate:flush_pending`. The tests use
that name.

The tests (`test_external_*.py`) start from real states. A scene runs the original on real data (compress a text, read a picture),
and a case repeats some of its calls of one function on both sides. `tests/differential/pick_calls.py` chooses those calls so that
together they run every basic block that any scene runs, and writes them to `tests/differential/calls/`. Its `blocks` column is what
was reached, not all the function has.

## Confirmed by comparison

**In the enhanced build** these are not the last word: other people's texts and pictures go through a JSON parser of our own (P0172,
`enhanced/external/cJSON`) and libpng 1.6.59 with zlib 1.3.2 (P0173, `enhanced/external/libpng`, only its reading half). `tests/untrusted/run.py` gives both 424,000
broken inputs under the address sanitizer; `tests/enhanced/test_untrusted.py` compares good ones with the originals. The game's own libpng still writes its screenshots.

- **zlib 1.2.3 and 1.2.5**: all 93 functions, unchanged, and their tables. The second was built with every external name prefixed
  `quazal_`.
- **libpng 1.2.15**: all 186 functions and the tables. Built with `PNG_NO_ASSEMBLER_CODE`: without it `png_struct` has three more members
  before `mem_ptr`. `png_default_warning` lost its unused first parameter to the original's compiler.
- **cJSON**: revision 2869195 ("fix \u parser"), as C++. Ubisoft's changes: `cJSON_malloc` and `cJSON_free` start as
  `cJSON_static_malloc` and `cJSON_static_free`, and `s_IsHooksSet` says whether `cJSON_InitHooks` replaced them.

## Evidence

- **OpenSSL**: `OpenSSL 1.0.1g 7 Apr 2014` and one such text for each part (182937A58 SSLv3, 182938858 RAND, 1829389B8 DSA).
  1.0.1g is the release that fixed Heartbleed; it is long out of support.
- **libcurl**: no version text is left. `Curl_setopt` (182315450) takes options up to 20219 (`CURLOPT_XFERINFOFUNCTION`) and 10224
  (`CURLOPT_LOGIN_OPTIONS`); the 7.34.0 release notes have the login options as new. The SSL code is still in `ssluse.c` and
  `sslgen.c`, which later versions have in `vtls/`. 7.35.0 isn't ruled out. Built without FTP and the other
  protocols, with threads for name lookups (`asyn-thread.obj`).
- **Lua**: `Lua 5.1` (1825E51F8) is `_VERSION`, which has no patch number. Changed: compiled as C++ below
  `code/engineservices/script/lua/`, and `lua_Number` is a float (`luaL_checknumber` returns one) while `lua_Integer` has 64 bits. A
  standard build of Lua therefore can't load its byte code, and a number keeps only 24 bits. By its code it is
  newer than 5.1.1 and older than 5.1.4, so 5.1.2 or 5.1.3 (not compared yet): `lua_resume` (180104E00) counts C calls and says
  `C stack overflow`, which 5.1.1's doesn't, and `luaV_settable` (1800FE630) goes on with a pointer into the metatable where 5.1.4 and
  5.1.5 take a copy first. Also changed:
  numbers print with `%f`; the hash of a number is its integer value (`luaH_getnum`, 1800FAB80); `os` has only `clock`, `date`, `difftime`
  and `time`; `lapi.cpp` ends with functions of Lua 4's kind (`lua_newtype`, `lua_tag`, `lua_xref`). All of it is in `Unity1.obj`.
- **libpng**: `1.2.15` at 1825ECDB4, which the game passes to `png_create_*_struct` (18016B81B, 180171DF9). The library compares it
  with its own.
- **zlib**: `deflate 1.2.x Copyright` and `inflate 1.2.x Copyright` at 182960B10 and 182962C50 (1.2.3), 1828E7D50 and 1828EB1B0
  (1.2.5), 182866230 and 182866268 (1.2.1, just before G4's LZO text). `1.2.3` at 1825B2814 is what the engine's own callers pass.
- **LZO**: `2.02` at 1825B2E10, 18285B810 and 182866298. `Gear::lzo_version` (181CC3C50) returns 0x2020 and
  `lzo_version_date` `Oct 17 2005`. The archives' unpacker is minilzo's `lzo1x_decompress` (18001CE30, 902 bytes, as long as
  Gear's at 181CC4430). LZO is GPL: its source can't be added to a repository with other terms. Write our own unpacker
  from the format, tested against this one.
- **LZMA**: `LzmaDec_DecodeInPlaceReal` (18001BEC0) and `LzmaDecodeInPlace` (18002E6A0,
  `code/core/lzma/lzmadecodesmall.cpp`), Ubisoft's rewrite around the SDK's `CLzmaDec`. Reconstruct it. No archive on PC uses it.
- **Expat**: the error table (182C11DA0) ends with 23, `unexpected parser state`. By Expat's own change list that error came with 1.95.1, and
  the next, for entities declared in parameter entities, with 1.95.4. `XML_ParserCreate_MM` takes an `IXML_Allocator*` and is C++: the game's
  authors changed it. It is about a decade older than the game.
- **Speex**: the resampler and `preprocess.obj` are there together with `misc.obj`, so a 1.2 beta. Only the narrow and wide band modes.
- **MiniUPnPc**: `User-Agent: OS/version, UPnP/1.0, MiniUPnPc/1.4`.
- **cJSON**: no version numbers existed then. `cJSON_Duplicate` and `parse_hex4` are there; `cJSON_ParseWithOpts` was expanded in
  `cJSON_Parse`, and `cJSON_Minify` wasn't used. It is compiled as one file, `cJSON_blob`, in C++.
- **ucpp**: only the error callbacks and `ucpp_malloc` carry its name in the MAP. The rest wasn't found.
- **jpgd, jpge**: Rich Geldreich's classes by name (`jpgd::jpeg_decoder`, `jpge::output_stream`), without a version text.

The game's Recast and Detour code (`code/fcx/fcxai/recastnavmesh/`) descends from the open-source libraries but has been rewritten for
SPU jobs. Treat it as the game's own.

## Closed libraries

Not candidates for a source: Havok, Quazal RendezVous and Storm, DARE (sound), Gear, Quark, UbiServices, HumanIK, Flash Lite, Bink,
NVIDIA's and AMD's. `docs/symbols.md` says how their functions are named.
