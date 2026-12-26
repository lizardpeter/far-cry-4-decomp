"""Direct calls to graphics resource methods, including both bases of an occlusion query."""
import random
import struct

from d3d11_com import new_object
from test_device3d import FORMATS, NS, case, numbers
from test_device3d_resources import OQ, query
from test_graphicstoolbox_shaderloading import A, destruct


def refcounts():
    rng = random.Random(9001)
    counts = [0, 1, 2, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF] + [rng.getrandbits(32) for _ in range(32)]
    return [lambda w, i=i, c=c: [query(w, i, begun=i % 2, issued=i // 2 % 2, count=c)] for i, c in enumerate(counts)]


def destroy_query(offset):
    def setup(w, i):
        q = query(w, i, begun=i >> 2 & 1, issued=i >> 3, count=0)
        if i & 2:
            w.u64(q + 0x20, 0)
        return [q + offset, i & 1]
    return numbers(setup, 16)


def destroy_layout(w, i):
    layout = new_object(w.m, "ID3D11InputLayout") if i & 2 else 0
    return [w.alloc(struct.pack("<QI4xQ", w.va("??_7CVertexDeclaration@Device3D@@6B@"), 0, layout)), i & 1]


CASES = [
    case("?GetTextureFormatName@Device3D@@YAPEBDW4Enum@SurfaceFormat@1@@Z", "cstr", FORMATS),
    case(f"?AddRef{OQ}UEAAXXZ", "void", refcounts()),
    case(f"?IsFullyIssued{OQ}UEBA_NXZ", "bool", numbers(
        lambda w, i: [query(w, i, begun=i & 1, issued=i >> 1 & 1, samples=1 << (i >> 2))], 16)),
    case(f"??_GCOcclusionQuery{NS}MEAAPEAXI@Z", "ptr", destroy_query(0)),
    case(f"??_ECOcclusionQuery{NS}O7EAAPEAXI@Z", "ptr", destroy_query(8)),
    case(f"??_GCVertexDeclaration{NS}UEAAPEAXI@Z", "ptr", numbers(destroy_layout, 4)),
    {"name": f"??_G{A}@@UEAAPEAXI@Z", "ret": "ptr",
     "inputs": [lambda w, i=i, f=f: [*destruct(i)(w), f] for i in range(30) for f in (0, 1)]},
]
