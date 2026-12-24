"""P0114: binary node files with several roots, and damaged ones"""
import random
import struct

import test_core_serialization_readonlybinarynode as nodes
from serialization_common import crc, ndfile, write_file
from session import Session

LOAD = "?LoadFromFile@CReadOnlyBinaryNode@@UEAA_NPEAVIFile@@@Z"
LEAF = (crc("A"), {1: b"12345678"}, [])


def content(m, at):
    """An attribute's, given where its size is stored"""
    first = m.read(at, 1)[0]
    if first == 0xFE:
        return content(m, at - struct.unpack("<I", m.read(at + 1, 4))[0])[0], at + 5
    n, at = (first, at + 1) if first < 0xFE else (struct.unpack("<I", m.read(at + 1, 4))[0], at + 5)
    return m.read(at, n), at + n


def loaded(m, index, table):
    """The tree that the game sees from this node of the index"""
    vtable, data, children = m.u64(index), m.u64(index + 0x10), struct.unpack("<I", m.read(index + 0x18, 4))[0]
    assert m.canon(vtable) == table, f"a node's vtable pointer is {vtable:X}"
    tag, count = struct.unpack("<IB", m.read(data, 5))
    at = data + 5
    if count == 0xFF:
        count, at = struct.unpack("<I", m.read(at, 4))[0], at + 4
    attributes = {}
    for _ in range(count):
        key = struct.unpack("<I", m.read(at, 4))[0]
        attributes[key], at = content(m, at + 4)
    offsets = struct.unpack(f"<{children}i", m.read(index + 0x28, 4 * children))
    return tag, attributes, [loaded(m, index + o, table) for o in offsets]


def load(s, data):
    s.m.reset()
    node = nodes.empty(s.w)
    ok = s.run(LOAD, [node, ndfile(s.w, data)], "bool")
    return ok, node, s.m.u64(node + 0x10)


def check(call):
    with Session(call) as s:
        table = s.w.va("??_7CReadOnlyBinaryNode_Fake@@6B@")
        assert s.run(LOAD, [nodes.empty(s.w), 0], "bool") == 0
        for tree, data in zip(nodes.TREES, nodes.FILES):  # one root: as before
            ok, _, index = load(s, data)
            assert ok and loaded(s.m, index, table) == tree
        for i in range(0, len(nodes.TREES) - 3):
            roots = nodes.TREES[i:i + 1 + i % 4]
            data = b"".join(write_file(t, bool(j % 3)) for j, t in enumerate(roots))
            ok, node, index = load(s, data)
            assert ok, f"{len(roots)} roots aren't loaded"
            first = roots[0]
            assert loaded(s.m, index, table) == (first[0], first[1], [*first[2], *roots[1:]]), f"{len(roots)} roots (from tree {i})"
            s.run("??1CReadOnlyBinaryNode@@UEAA@XZ", [node], original=True)  # the original's destructor frees it
        rng = random.Random(4)
        whole = write_file(nodes.TREES[5]) + write_file(LEAF)
        ends = {len(write_file(nodes.TREES[5])), len(whole)}
        for cut in sorted(rng.sample(range(len(whole)), min(120, len(whole)))):
            ok, node, index = load(s, whole[:cut])
            assert ok == (cut in ends), f"cut off after {cut} of {len(whole)} bytes: {ok}"
            assert ok or index == 0
        for _ in range(300):  # must neither crash nor run for ever, whatever it says
            data = bytearray(whole)
            for _ in range(rng.randrange(1, 5)):
                data[rng.randrange(len(data))] = rng.choice((0, 1, 0x7F, 0xFD, 0xFE, 0xFF, rng.randrange(256)))
            ok, node, index = load(s, bytes(data))
            if ok:
                loaded(s.m, index, table)


CASES = [{"name": LOAD, "ret": "bool", "fakes": nodes.FAKES, "real": nodes.REAL, "check": check, "imports": {"WriteFile": lambda r: 1}}]
