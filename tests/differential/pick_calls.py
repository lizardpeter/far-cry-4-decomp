#!/usr/bin/env python3
"""Choose, for every function of an open-source library, the calls that its test starts from.

    python3 tests/differential/pick_calls.py <test module> <directory under src/external> [<more>]

Plays each of the module's SCENES (libfixtures.py) in the original, records which basic blocks of a function each of its
calls runs, and keeps the fewest calls that together run all the blocks any of them does, and a few more for their
values. Writes tests/differential/calls/<directory>.tsv and prints what no scene reaches. Functions the module has cases
of its own for are left out if its OWN names them. Run it again after changing the scenes.
"""
import importlib
import json
import random
import subprocess
import sys
import time
from bisect import bisect_right
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(ROOT / "tools")]
import external  # noqa: E402
from harness import Machine, World  # noqa: E402
from tables import read_tsv, write_tsv  # noqa: E402
from unicorn import UC_HOOK_BLOCK  # noqa: E402

MORE = 4


def kind(type_):
    t = type_.replace("const ", "").strip()
    if t.endswith(("*", "]")) or "(*)" in t:
        return "ptr"
    return {"void": "void", "float": "float", "double": "double", "unsigned char": "u8", "char": "u8", "short": "u16",
            "unsigned short": "u16", "long long": "u64", "unsigned long long": "u64", "bool": "bool"}.get(t, "u32")


def prototypes(folder, lib):
    """{(source, name as the object has it): (result, arguments)}"""
    found, cxx = {}, lib.get("cxx", False)
    here = external.stage(folder, lib, ROOT / "build/pc_proto/external" / folder.name)
    for source in lib["sources"]:
        cmd = external.command(folder, lib, here) + ["-fsyntax-only", "-Xclang", "-ast-dump=json", str(here / source)]
        if cxx:
            cmd[1:1] = ["-x", "c++"]
        tree = json.loads(subprocess.run(cmd, capture_output=True, check=True).stdout)
        for d in tree["inner"]:
            for f in d.get("inner", []) if d["kind"] == "LinkageSpecDecl" else [d]:
                if f["kind"] != "FunctionDecl" or not any(i["kind"] == "CompoundStmt" for i in f.get("inner", [])):
                    continue
                args = [i["type"].get("desugaredQualType", i["type"]["qualType"]) for i in f["inner"]
                        if i["kind"] == "ParmVarDecl"]
                result = f["type"].get("desugaredQualType", f["type"]["qualType"]).split("(")[0]
                kinds = "".join({"float": "f", "double": "d"}.get(kind(a), "p") for a in args)
                found[source, f.get("mangledName", f["name"]) if cxx else f["name"]] = (result, kinds)
    return found


def main():
    module = importlib.import_module(sys.argv[1])
    m = Machine("pc_proto", ROOT / "originals")
    inventory = {int(r["va"], 16): int(r["size"]) for r in read_tsv(ROOT / "analysis/pc_proto/functions.tsv")}
    defined = [r for r in read_tsv(ROOT / "build/pc_proto/defined.tsv") if r["kind"] == "function" and r["va"]]
    for folder, lib in external.libraries():
        if folder.name not in sys.argv[2:]:
            continue
        types, scenes = prototypes(folder, lib), module.SCENES[folder.name]
        targets, starts = {}, {}
        for r in defined:
            source = Path(r["src"])
            if source.parent == folder.relative_to(ROOT) and r["name"] not in getattr(module, "OWN", ()):
                plain = r["name"].split(":")[-1]
                t = types.get((source.name, plain)) or types[source.name, plain.removeprefix(lib.get("prefix", ""))]
                targets[r["name"]], starts[m.vas[r["name"]][0]] = t, r["name"]
        vas = sorted(starts)
        ends = {va: va + inventory.get(va, 1) for va in vas}
        runs = {t: [] for t in targets}  # this scene's calls: (n, blocks)
        shapes = {t: {} for t in targets}  # {blocks: (scene, n) of the first call that ran just these}
        rng = random.Random(1)
        others = {t: [] for t in targets}  # a few calls more, picked at random

        def block(mu, address, size, _):
            i = bisect_right(vas, address) - 1
            if i >= 0 and address < ends[vas[i]]:
                calls = runs[starts[vas[i]]]
                if calls:
                    calls[-1][1].add(address)

        hook = m.mu.hook_add(UC_HOOK_BLOCK, block, begin=vas[0], end=max(ends.values()))
        for name, scene in scenes.items():
            m.use(**scene.use)
            began = time.time()
            scene.run(World(m), list(targets), lambda t: runs[t].append((len(runs[t]), {m.vas[t][0]})))
            if scene.failure or time.time() - began > 5:
                print(f"{name}: {scene.failure} ({time.time() - began:.1f} s)", flush=True)
            for t, calls in runs.items():
                for n, blocks in calls:
                    shapes[t].setdefault(frozenset(blocks), (name, n))
                if calls:
                    others[t].append((name, rng.randrange(len(calls))))
                calls.clear()
        m.mu.hook_del(hook)
        rows, order = [], {name: i for i, name in enumerate(scenes)}
        for t, (ret, kinds) in sorted(targets.items(), key=lambda x: m.vas[x[0]][0]):
            left, picked = set().union(*shapes[t]), set()
            if not left:
                print(f"no scene reaches {t}")
                continue
            total = len(left)
            while left:
                best = max(shapes[t], key=lambda b: len(b & left))
                picked.add(shapes[t][best])
                left -= best
            rest = sorted(set(others[t]) - picked)
            picked |= set(rng.sample(rest, min(MORE, len(rest))))
            by_scene = {}
            for name, n in sorted(picked, key=lambda c: (order[c[0]], c[1])):
                by_scene.setdefault(name, []).append(str(n))
            rows.append((t, module.RETURNS.get(t, kind(ret)) if hasattr(module, "RETURNS") else kind(ret), kinds, str(total),
                         " ".join(f"{s}:{','.join(n)}" for s, n in by_scene.items())))
        (HERE / "calls").mkdir(exist_ok=True)
        write_tsv(HERE / "calls" / f"{folder.name}.tsv", ["function", "ret", "args", "blocks", "calls"], rows)
        print(f"{folder.name}: {len(rows)} of {len(targets)} functions, "
              f"{sum(len(r[4].replace(',', ' ').split()) for r in rows)} calls")


if __name__ == "__main__":
    main()
