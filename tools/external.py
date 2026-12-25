#!/usr/bin/env python3
"""The open-source libraries that the original links in, built from their own published source.

    python3 tools/external.py verify [<directory>]     download each archive and compare src/external/ with it
                                                       (and enhanced/external/, which only the enhanced build has)

src/external/<directory>/ holds the library's files exactly as published, its licence among them, and a build.toml:

    source, archive, strip   where the files are from: a page, the .tar.gz, and the folder in it that they are under
    archive_sha256           what `verify` expects it to be
    sources                  the files to compile. A name that isn't in the archive is a file of ours: put it in `ours`
    cxx                      true: compile as C++, as the original's authors did
    flags                    more compiler options; $ROOT is this repository
    changes                  a patch with the changes that the original's authors made (git diff form, -p1)
    lib                      the library's name in the MAP's `lib` column; `objects` = {source file or "*": object} where they differ
    absent                   functions that the original hasn't got, because only code its linker dropped calls them: a
                             call to one is a trap
    prefix                   what the original's build put before every external name

tools/build_recon.py compiles them with the same calling convention and tests them as it does the rest of src/. A file
static gets its name exported when the MAP has it. Names are the MAP's; one that the MAP has more than once (two zlibs) is
exported as `<directory>/<object>:<name>`, which the tests then use.
"""
import hashlib
import io
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tomllib
import urllib.request
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXTERNAL = ROOT / "src" / "external"
FLAGS = ["--target=x86_64-pc-windows-msvc", "-O1", "-ffp-contract=off", "-fno-math-errno", "-fno-stack-protector",
         "-ffreestanding", "-fno-builtin", "-fms-extensions", "-fms-compatibility-version=16.00", "-w",
         f"-I{ROOT / 'include' / 'crt'}"]
EXTERN, STATIC = 2, 3  # COFF storage classes


@lru_cache
def libraries():
    return [(p.parent, tomllib.loads(p.read_text())) for p in sorted(EXTERNAL.glob("*/build.toml"))]


def absent():
    return {name for _, lib in libraries() for name in lib.get("absent", [])}


def owns(path):
    """Whether a file under src/ belongs to one of them (the original has an external/ of its own)."""
    return any(folder in path.parents for folder, _ in libraries())


def stage(folder, lib, out):
    """The files to compile: the published ones, or a patched copy. Only what changed is written again."""
    if "changes" not in lib:
        return folder
    fresh = out.with_name(out.name + ".new")
    shutil.rmtree(fresh, ignore_errors=True)
    shutil.copytree(folder, fresh)
    if subprocess.run(["patch", "-s", "-p1", "-d", str(fresh), "-i", str(folder / lib["changes"])]).returncode:
        sys.exit(f"{folder / lib['changes']} doesn't apply")
    for p in fresh.rglob("*"):
        old = out / p.relative_to(fresh)
        if p.is_file() and not (old.exists() and old.read_bytes() == p.read_bytes()):
            old.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(p, old)
    shutil.rmtree(fresh)
    return out


def command(folder, lib, here):
    """The compiler and its options for a library whose files are at `here`."""
    flags = [f.replace("$ROOT", str(ROOT)) for f in lib.get("flags", [])]
    cxx = lib.get("cxx", False)
    return ["clang++" if cxx else "clang", *FLAGS, "-std=c++14" if cxx else "-std=gnu89", f"-I{here}", *flags]


class Coff:
    """An object's symbols, to rename and to make external."""

    def __init__(self, path):
        self.path, data = path, path.read_bytes()
        _, _, _, at, self.count, _, _ = struct.unpack_from("<HHIIIHH", data)
        self.head, self.table, self.strings = data[:at], bytearray(data[at:at + 18 * self.count]), \
            bytearray(data[at + 18 * self.count:])

    def symbols(self):
        """(offset in the table, name, section, storage class)"""
        i = 0
        while i < self.count:
            raw = self.table[18 * i:18 * i + 18]
            zero, offset = struct.unpack_from("<II", raw)
            name = raw[:8].rstrip(b"\0") if zero else self.strings[offset:self.strings.index(b"\0", offset)]
            yield 18 * i, bytes(name).decode(), struct.unpack_from("<h", raw, 12)[0], raw[16]
            i += 1 + raw[17]

    def set(self, at, name):
        struct.pack_into("<II", self.table, at, 0, len(self.strings))
        self.strings += name.encode() + b"\0"
        self.table[at + 16] = EXTERN

    def save(self):
        struct.pack_into("<I", self.strings, 0, len(self.strings))
        self.path.write_bytes(self.head + self.table + self.strings)


def map_name(name, cxx):
    """What the MAP calls a static: clang has `function.variable` for a function's own in C, and in C++ it decorates a
    file's variable."""
    if cxx:
        m = re.fullmatch(r"\?(\w+)@@3.*", name)
        return m[1] if m else name
    m = re.fullmatch(r"(\w+)\.(\w+)", name)
    return f"?{m[2]}@?1??{m[1]}@@9@9" if m else name


def build(out, original):
    """Compile every library. Returns [(source, object)] and {exported name: address} for names the MAP has repeatedly."""
    made, addresses = [], {}
    for folder, lib in libraries():
        here = stage(folder, lib, out / "external" / folder.name)
        cxx, prefix, objects = lib.get("cxx", False), lib.get("prefix", ""), []
        for source in lib["sources"]:
            obj = out / "obj" / f"external_{folder.name}_{Path(source).stem}.obj"
            raw, unit = obj.with_suffix(".raw"), obj.with_suffix(".cpp" if cxx else ".c")
            # the annotation is a use: it keeps every static, a function's with the calling convention of any other
            text = ('#pragma clang attribute push(__attribute__((annotate("original"))), '
                    "apply_to = any(function, variable(is_global)))\n"
                    f'#include "{here / source}"\n#pragma clang attribute pop\n')
            if not unit.exists() or unit.read_text() != text:
                unit.write_text(text)
            dep = obj.with_suffix(".d")
            used = [] if not dep.exists() else dep.read_text().replace("\\\n", " ").split()[1:]
            used = [Path(p) for p in used] + [Path(__file__), folder / "build.toml"]
            if not raw.exists() or not dep.exists() \
                    or any(not p.exists() or p.stat().st_mtime >= raw.stat().st_mtime for p in used):
                raw.unlink(missing_ok=True)
                cmd = [*command(folder, lib, here), "-MD", "-MF", dep, "-c", unit, "-o", raw]
                if subprocess.run([str(c) for c in cmd]).returncode:
                    sys.exit(f"{folder.name}/{source} doesn't compile")
            shutil.copyfile(raw, obj)
            objects.append((source, Coff(obj)))

        objects_ = lib.get("objects", {})

        def rename(name, source):
            """(the name to export, its address if the MAP can't tell by the name), or None if the MAP hasn't got it"""
            obj = objects_.get(source, objects_.get("*", Path(source).stem + ".obj"))
            rows = original.get(name, [])
            mine = [r for r in rows if r["lib"] == lib["lib"] and r["obj"] == obj]
            if not mine:
                return None
            if len(rows) == 1:
                return name, None
            return f"{folder.name}/{Path(obj).stem}:{name}", mine[0]["va"]

        external = {}
        for source, coff in objects:
            for _, name, section, kind in coff.symbols():
                if kind == EXTERN and section > 0 and not name.startswith((".", "__real@", "__xmm@", "??_C@")):
                    external[name] = rename(prefix + name, source) or (prefix + name, None)
        for source, coff in objects:
            for at, name, section, kind in list(coff.symbols()):
                new = external.get(name) if kind == EXTERN else None
                if kind == STATIC and section > 0 and not name.startswith((".", "__real@", "__xmm@", "??_C@")):
                    new = rename(map_name(name, cxx), source)
                    if new is None and prefix and "." in name:
                        new = rename(map_name(prefix + name, cxx), source)
                if new and (new[0] != name or kind == STATIC):
                    coff.set(at, new[0])
                    if new[1]:
                        addresses[new[0]] = new[1]
            coff.save()
            made.append((folder / source, coff.path))
    return made, addresses


def verify(only):
    """Every published file is the archive's, byte for byte."""
    bad = 0
    enhanced = [(p.parent, tomllib.loads(p.read_text())) for p in sorted((ROOT / "enhanced/external").glob("*/build.toml"))]
    for folder, lib in [*libraries(), *enhanced]:
        if only and folder.name != only:
            continue
        data = urllib.request.urlopen(lib["archive"]).read()
        if hashlib.sha256(data).hexdigest() != lib["archive_sha256"]:
            print(f"{folder.name}: the archive's sha256 is {hashlib.sha256(data).hexdigest()}")
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            theirs = {m.name.removeprefix(lib["strip"]): m for m in tar.getmembers() if m.isfile()}
            ours = {"build.toml", lib.get("changes"), *lib.get("ours", [])}
            files = [p for p in sorted(folder.rglob("*")) if p.is_file()]
            for p in files:
                rel = p.relative_to(folder).as_posix()
                if rel not in ours and (rel not in theirs or tar.extractfile(theirs[rel]).read() != p.read_bytes()):
                    print(f"{folder.name}/{rel} is not the published file")
                    bad += 1
        print(f"{folder.name}: {len(files)} files, compared with {lib['archive']}")
    return 1 if bad else 0


if __name__ == "__main__":
    if sys.argv[1:2] != ["verify"]:
        sys.exit(__doc__)
    sys.exit(verify(sys.argv[2] if len(sys.argv) > 2 else None))
