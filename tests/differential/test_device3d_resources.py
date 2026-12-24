"""The device layer's structured and constant buffers, occlusion queries, render state objects, vertex declarations and
texture streaming, over the fake objects of d3d11_com.py"""
import random
import struct

from d3d11_com import new_object
from test_device3d import DEV, FRAMES, NS, REUSE, Rig, case, numbers

SB = "@CStructuredBufferTypeless@Device3D@@"
OQ = "@COcclusionQuery@Device3D@@"
RS = "@CRenderStateCacheNative@@"
OBJECT = "AEAVIDeviceObject@"
CASES = []


# --- CStructuredBufferTypeless
TYPES = (0, 2, 4, 6, 0xC, 0x14, 0x1C, 0x44, 0x4C, 0x54, 0x10, 0x40, 8, 1)


def make(w, i):
    r = Rig(w, i, device_fields={"fail": (0, 1, 2, 4, 8)[i // len(TYPES) % 5]})
    # the two counts of a view that nothing sets before CreateBuffer's success is known to matter
    b = w.alloc(b"\xCD" * 0x10 + bytes(0x18) + b"\xCD" * 0x18 + bytes(8))
    return [b, 100 + 7 * i, (4, 16, 12, 4, 6)[i % 5], r and (0, 0x8880)[i % 2], TYPES[i % len(TYPES)]]


def structured(w, i, lock_type=0xFFFFFFFF, pointer=0x9990, locked=None):
    b = w.alloc(0x48)
    w.write(b, struct.pack("<4I", 4, 8, 64, 8))
    w.u64(b + 0x10, new_object(w.m, "ID3D11Buffer", desc=[64, 2, 8, 0, 0, 8], pointer=pointer))
    w.u64(b + 0x40, new_object(w.m, "ID3D11Buffer", desc=[64, 3, 0, 0x20000, 0, 8], pointer=pointer and pointer + 0x1000))
    w.u32(b + 0x28, lock_type)
    if locked is not None:
        w.write(b + 0x30, struct.pack("<QII", w.alloc(bytes(range(64))), locked, 64 << 6))
    return b


def lock(w, i):
    Rig(w, i)
    b = structured(w, i, pointer=0 if i % 7 == 6 else 0x9990, locked=(None, 0, 64)[i % 3])
    return [b, i % 8, 2, w.alloc(b"\xCD" * 8), (0, 1, 4, 5, 2, 1)[i % 6]]


def map_buffer(w, i):
    Rig(w, i)
    return [structured(w, i, pointer=0 if i % 7 == 6 else 0x9990), i % 8, w.alloc(b"\xCD" * 8), (0, 1, 4, 5, 2, 3)[i % 6]]


def unlock(w, i):
    Rig(w, i, immediate=i % 4 < 2)
    return [structured(w, i, (0, 1, 4, 5, 2, 0xFFFFFFFF)[i % 6], locked=i % 64)]


def lock_native(w, i):
    Rig(w, i)
    b = structured(w, i, pointer=0 if i % 5 == 4 else 0x9990)
    return [b, w.m.u64(b + (0x10, 0x40)[i & 1]), i, w.alloc(b"\xCD" * 8), 1 + i % 5]


def copied(w, i):
    Rig(w, i, immediate=i % 2 == 0)
    return [structured(w, i)]


CASES += [
    case(f"?Initialize{SB}QEAAXKKPEAXW4Enum@StructuredBufferCreationType@2@@Z", "void", numbers(make, 10 * len(TYPES))),
    case(f"?Lock{SB}QEAA_NKKPEAPEAXW4Enum@LockType@2@@Z", "bool", numbers(lock, 42)),
    case(f"?Lock{SB}QEAA_NPEAUID3D11Buffer@@KPEAPEAXW4D3D11_MAP@@@Z", "bool", numbers(lock_native, 20)),
    case(f"?Map{SB}QEAA_NKPEAPEAXW4Enum@LockType@2@@Z", "bool", numbers(map_buffer, 42)),
    case(f"?Unlock{SB}QEAAXXZ", "void", numbers(unlock, 24)),
    case(f"?UnMap{SB}QEAAXXZ", "void", numbers(unlock, 24)),
    case(f"?CopyResource{SB}QEAA_NXZ", "bool", numbers(copied, 4)),
]


# --- CConstantBuffer
def constants(w, i):
    r = Rig(w, i, immediate=i % 2 == 0)
    b = w.alloc(struct.pack("<4Q", 64, 0, new_object(w.m, "ID3D11Buffer", pointer=(0x9990, 0)[i % 3 == 2]), 0))
    return [b, r.object]


def new_constants(w, i):
    Rig(w, i, device_fields={"fail": i & 1})
    return [w.alloc(b"\xCD" * 0x20), (16, 912, 6016)[i % 3]]


CASES += [
    case("??0CConstantBuffer@@IEAA@K@Z", "ptr", numbers(new_constants, 6)),
    case(f"?Lock@CConstantBuffer@@QEAAPEAX{OBJECT}Device3D@@@Z", "ptr", numbers(constants, 6)),
    case(f"?Unlock@CConstantBuffer@@QEAAX{OBJECT}Device3D@@@Z", "void", numbers(constants, 4)),
]


# --- COcclusionQuery
ANSWERS = ([0], [1, 0], [1, 1, 1, 0], [0x887A0005], [0x80004005, 0], [0x80004005, 0x887A0005], [2])


def query(w, i, begun=0, issued=0, samples=1, count=1, result=0):
    q = w.alloc(0x30)
    w.u64(q, w.va(f"??_7COcclusionQuery{NS}6BIOcclusionTest@1@@"))
    w.u64(q + 8, w.va(f"??_7COcclusionQuery{NS}6BCRecreatableResource@@@"))
    answers = ANSWERS[i % len(ANSWERS)]
    w.u64(q + 0x20, new_object(w.m, "ID3D11Query", desc=answers + [answers[-1]] * (8 - len(answers)), pointer=result))
    w.write(q + 0x18, struct.pack("<I4B", count, samples, 1, 0, 0))
    w.write(q + 0x28, bytes([begun, issued]))
    return q


COUNTS = (0, 1, 7, 8, 9, 0x1_0000_0005, 0xFFFFFFFF)


def get_result(w, i):
    Rig(w, i, immediate=i % 2 == 0)
    wait = i // len(ANSWERS) % 2
    q = query(w, i, issued=i % 13 != 5, samples=(1, 2, 4, 8)[i % 4], result=COUNTS[i // 3 % len(COUNTS)])
    return [q, w.alloc(b"\xCD" * 4), wait]


def begin(w, i):
    r = Rig(w, i, immediate=i % 2 == 0)
    r.put(0x1C4, struct.pack("<I", (1, 4, 0x108)[i % 3]))
    q = query(w, i // 6, begun=i % 5 == 4, issued=i // 2 % 2, samples=2, result=COUNTS[i // 4 % len(COUNTS)])
    return [q, r.object, i % 3]


def end(w, i):
    r = Rig(w, i, immediate=i % 2 == 0)
    return [query(w, i, begun=1), r.object, i % 3]


def created(w, i):
    Rig(w, i, device_fields={"fail": i & 1})
    return [(1, 1, 0, 2)[i % 4]]


def release(w, i):
    Rig(w, i)
    q = query(w, i, count=1 + i % 3)
    if i % 4 == 3:
        w.u64(q + 0x20, 0)
    return [q]


CASES += [
    case(f"?CreateOcclusionTest{NS}YAPEAVIOcclusionTest@1@W4EOcclusionType@1@@Z", "ptr", numbers(created, 8)),
    case(f"?ReleaseOcclusionTest{NS}YAXPEAVIOcclusionTest@1@W4EOcclusionType@1@@Z", "void", [
        lambda w, i=i: Rig(w, i) and [query(w, i, count=i) if i else 0, 1] for i in range(3)]),
    case(f"?Initialize{OQ}MEAA_NXZ", "bool", [
        lambda w, i=i: Rig(w, 0, device_fields={"fail": i}) and [w.alloc(0x30)] for i in range(2)]),
    case(f"?Release{OQ}UEAAXXZ", "void", numbers(release, 12)),
    case(f"?Begin{OQ}UEAA_N{OBJECT}2@W4EOcclusionQuery@2@@Z", "bool", numbers(begin, 90)),
    case(f"?End{OQ}UEAAX{OBJECT}2@W4EOcclusionQuery@2@@Z", "void", numbers(end, 6)),
    case(f"?GetResult{OQ}UEAA_NAEAK_N@Z", "bool", numbers(get_result, 140)),
]


# --- CRenderStateCacheNative
def random_states(rng, i):
    words = [rng.getrandbits(64) for _ in range(4)]
    if i % 4 == 1:  # none of the states this object is made from
        words[0] &= ~(0xFFF13C0018F | 0x1000000FF070 | 0xC100800)
    if i % 4 == 2:  # one of them, or one of the others
        words[0] = 1 << i // 4 % 45
    for at in (0, 5):  # colour factors there are
        words[3] = words[3] & ~(31 << at) | rng.randrange(20) << at
    bias = struct.pack("<2f", rng.choice((0.0, 1e-5, -2.5e-6, 0.001, -1.0, rng.uniform(-1, 1))), rng.uniform(-4, 4))
    return struct.pack("<4Q", *words) + bias


def build(w, i):
    rng = random.Random(i)
    Rig(w, i, device_fields={"fail": i % 9 == 8}, config={0: 0})
    config = w.alloc(0xAE0)
    w.u32(config + 0xADC, i % 3 == 2)
    w.u64(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), config)
    return [w.alloc(16), w.alloc(random_states(rng, i))]


def native(w, i):
    """A cache with some sets of objects, sorted by id, asked for one it has or hasn't."""
    cache, states = build(w, i)
    ids = sorted(random.Random(i + 500).sample(range(1, 60), i % 6))
    pairs = b"".join(struct.pack("<4Q", 0x1_0000_0000 + n, *(new_object(w.m, k) if (n + j) % 5 else 0 for j, k in enumerate(
        ("ID3D11BlendState", "ID3D11DepthStencilState", "ID3D11RasterizerState")))) for n in ids)
    if ids:
        w.write(cache, struct.pack("<QII", w.alloc(pairs), len(ids), len(pairs) << 6))
    wanted = ids[i % len(ids)] if ids and i % 3 == 0 else i % 60
    return [cache, 0x1_0000_0000 + wanted, states]


def objects(w, i):
    one = [w.alloc(struct.pack("<3Q", *(new_object(w.m, "ID3D11BlendState") if i >> k + 3 * j & 1 else 0 for k in range(3))))
           for j in range(2)]
    if i % 16 == 15:  # the same objects in both
        w.write(one[1], w.read(one[0], 24))
    Rig(w, i)
    return one


STATES = "AEBVCRenderStates@@@Z"
CASES += [
    case(f"?BuildBlendStateObject{RS}AEAAPEAUID3D11BlendState@@{STATES}", "ptr", numbers(build, 180)),
    case(f"?BuildDepthStencilStateObject{RS}AEAAPEAUID3D11DepthStencilState@@{STATES}", "ptr", numbers(build, 180)),
    case(f"?BuildRasterizerStateObject{RS}AEAAPEAUID3D11RasterizerState@@{STATES}", "ptr", numbers(build, 180)),
    case(f"?GetRenderStatesNative{RS}QEAAAEBUCRenderStatesNativeObjects@@_K{STATES}", "ptr", numbers(native, 60)),
    case("??1CRenderStatesNativeObjects@@QEAA@XZ", "void", numbers(lambda w, i: objects(w, i)[:1], 8)),
    case("??4CRenderStatesNativeObjects@@QEAAAEAU0@AEBU0@@Z", "ptr", numbers(objects, 64)),
]


# --- CVertexDeclaration
def elements(w, i, first=()):
    rng = random.Random(i)
    Rig(w, i, device_fields={"fail": i % 5 == 4})
    count = (1, 5, 16, 3, 0)[i % 5]
    data = b"".join(struct.pack("<7I", rng.randrange(4), rng.randrange(64), rng.randrange(16), 0, rng.randrange(16),
                                rng.randrange(2), rng.randrange(3)) for _ in range(count))
    return [*first, w.alloc(data or bytes(8)), count, w.alloc(struct.pack("<QII", 0x7770, 123 + i, 0))]


def declaration(w, i):
    this = w.alloc(struct.pack("<3Q", w.va("??_7CVertexDeclaration@Device3D@@6B@"), 1, 0))
    return elements(w, i, [this])


ELEMENTS = "QEBUVertexDeclarationElement@"
CASES += [
    case(f"?Initialize@CVertexDeclaration{NS}UEAAX{ELEMENTS}2@KPEBVCDataBlob@@@Z", "void", numbers(declaration, 60)),
    case(f"?CreateVertexDeclaration{NS}YAPEAVCVertexDeclaration@1@{ELEMENTS}1@KPEBVCDataBlob@@@Z", "ptr",
         numbers(elements, 20)),
]


# --- textures written through staging copies: FindStagingTexture, CreateTexture, AddTopMip
PUSH = ("?push_back@?$deque@UReUsePair@CRenderDeviceD3D11@Device3D@@V?$CMTSafeAllocator@UReUsePair@CRenderDeviceD3D11"
        "@Device3D@@VCMTSafeHeap@@@@@std@@QEAAXAEBUReUsePair@CRenderDeviceD3D11@Device3D@@@Z")
FIND = f"?FindStagingTexture{DEV}QEAAPEAUID3D11Texture2D@@AEAUD3D11_MAPPED_SUBRESOURCE@@AEBUD3D11_TEXTURE2D_DESC@@@Z"
REUSABLE = f"?FindReusableTexture{DEV}QEAAPEAVCTexture@2@AEBUD3D11_TEXTURE2D_DESC@@@Z"
DX = "@DirectX@@"
LOAD = f"?LoadFromDDSMemory{DX}YAJPEBX_KKPEAUTexMetadata@1@AEAVScratchImage@1@@Z"
META = f"?GetMetadataFromDDSMemory{DX}YAJPEBX_KKAEAUTexMetadata@1@@Z"
IMAGE = f"?GetImage@ScratchImage{DX}QEBAPEBUImage@2@_K00@Z"
RELEASE = f"?Release@ScratchImage{DX}QEAAXXZ"
OVERRIDE = f"?OverrideFormat@ScratchImage{DX}QEAA_NW4DXGI_FORMAT@@@Z"
INIT = "?Initialize@CTexture@Device3D@@QEAAXPEBXK0W4Enum@ColorSpace@2@K@Z"
LOCKIT = {n: lambda r: r.arg(0) for n in ("??0_Lockit@std@@QEAA@H@Z", "??1_Lockit@std@@QEAA@XZ")}


def u32s(r, va, n):
    return struct.unpack(f"<{n}I", r.read(va, 4 * n))


def seen_push(r):
    pair = r.arg(1)
    r.m.calls.append(("push_back", r.arg(0), r.m.u64(pair), u32s(r, pair + 8, 12)))
    return 0


def metadata(r):
    if r.m.dds["bad"] == 1:
        return 0x80004005
    r.write(r.arg(3), r.m.dds["meta"])
    return 0


def load(r):
    if r.m.dds["bad"] == 2:
        return 0x80004005
    r.write(r.arg(3), r.m.dds["meta"])
    r.m.calls.append(("LoadFromDDSMemory", r.arg(0), r.arg(1)))
    return 0


def image(r):
    mip = r.arg(1)
    r.m.calls.append(("GetImage", mip, r.arg(2), r.arg(3)))
    return r.m.dds["images"] + 0x30 * mip


def reusable(r):
    r.m.calls.append(("FindReusableTexture", u32s(r, r.arg(1), 11)))
    return r.m.dds["reusable"]


def staging(r):
    r.m.calls.append(("FindStagingTexture", u32s(r, r.arg(2), 11)))
    d = r.m.dds
    d["asked"] += 1
    if not d["staging"] or d["asked"] % 3 == 2:
        return 0
    r.write(r.arg(1), struct.pack("<QII", d["mapped"], d["pitch"], 0))
    return d["staging"]


DDS = {META: metadata, LOAD: load, IMAGE: image, RELEASE: lambda r: r.m.calls.append(("Release",)) or 0,
       OVERRIDE: lambda r: r.m.calls.append(("OverrideFormat", r.arg(1) & 0xFFFFFFFF)) or 1,
       f"?MakeTypeless{DX}YA?AW4DXGI_FORMAT@@W42@@Z": lambda r: (r.arg(0) & 0xFFFFFFFF) + 100,
       REUSABLE: reusable, FIND: staging}


def dds(w, i, width, height, mips, bad=0, flags=0, dimension=3, texture=None):
    """A picture as DirectXTex would give it. Rows are of blocks of 8 bytes for 4 pixels each way."""
    images, sizes = b"", []
    for m in range(mips):
        x, y = max(width >> m, 1), max(height >> m, 1)
        pitch = (x + 3) // 4 * 8
        rows = (y + 3) // 4
        pixels = w.alloc(bytes((m * 37 + k) & 0xFF for k in range(pitch * rows)))
        images += struct.pack("<2QI4x3Q", x, y, 71, pitch, pitch * rows, pixels)
        sizes.append(pitch * rows)
    w.m.dds = {
        "bad": bad, "meta": struct.pack("<5Q4I", width, height, 1, 1, mips, flags, 71, dimension, 0)[:0x38],
        "images": w.alloc(images), "reusable": texture or 0, "asked": i % 2, "pitch": (16, 64, 512)[i % 3],
        "staging": i % 4 and new_object(w.m, "ID3D11Texture2D", desc=[4, 4, 1, 1, 71, 1, 0, 3, 0, 0x10000, 0], pointer=0x9990),
        "mapped": w.alloc(512 * 16)}


def find_staging(w, i):
    rng = random.Random(i)
    desc = [64, 32, 1, 1, 71, 1, 0, 0, 8, 0, 0]
    r = Rig(w, i, device_fields={"fail": i % 7 == 6, "pointer": i % 3 * 0x7770})
    w.u32(w.va(FRAMES), 4000 + i)
    size, n, offset = 8, i % 5, i % 8
    blocks = []
    for k in range(n):
        other = list(desc)
        if rng.random() < 0.6:
            other[rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10))] += 1
        texture = new_object(w.m, "ID3D11Texture2D", desc=other, pointer=0x9990 if rng.random() < 0.6 else 0)
        blocks.append(w.alloc(struct.pack("<Q12I", texture, *other, 77)))
    table = [0] * size
    for k, b in enumerate(blocks):
        table[(offset + k) % size] = b
    w.write(r.device + 0x238, struct.pack("<4Q", w.alloc(struct.pack(f"<{size}Q", *table)), size, offset, n))
    return [r.device, w.alloc(b"\xCD" * 16), w.alloc(struct.pack("<11I", *desc))]


def create_texture(w, i):
    r = Rig(w, i)
    texture = r.texture(native=i % 11 != 10) if i % 5 else None
    shapes = ((64, 32, 7), (16, 16, 5), (8, 64, 4), (128, 128, 1), (4, 4, 3))
    dds(w, i, *shapes[i % 5 if i % 2 else i // 2 % 5], bad=(0, 0, 0, 1, 0, 2)[i % 6], flags=4 if i % 9 == 8 else 0,
        dimension=4 if i % 10 == 9 else 3, texture=texture)
    return [r.device, 0x8880, 1000 + i, 0x8890, i % 2, (0, 1, 2, 9, 0xFFFFFFFF)[i % 5]]


def initialized(r):
    r.m.calls.append(("CTexture::Initialize", r.arg(1), r.arg(2) & 0xFFFFFFFF, r.arg(3), r.arg(4) & 0xFFFFFFFF,
                      r.arg(5) & 0xFFFFFFFF))
    if r.arg(2) % 3:
        r.write(r.arg(0), struct.pack("<Q", new_object(r.m, "ID3D11Texture2D", desc=[4, 4, 1, 1, 71, 1, 0, 0, 8, 0, 0])))
    return 0


def pooled(r):
    r.m.calls.append(("AddReusableTexture", r.arg(1), r.read(r.arg(1), 0x24)))
    return 0


def add_mip(w, i):
    r = Rig(w, i, device_fields={"fail": i % 7 == 6})
    desc = [32, 16, 5, 1, 71, 1, 0, 0, 8, 0, 0]
    t = r.texture(desc, native_format=70, count=2)
    other = r.texture([64, 32, 6, 1, 70, 1, 0, 0, 8, 0, 0], count=2 + i % 3, native_format=70) if i % 3 else None
    size = [(64, 32), (64, 32), (64, 32), (64, 16), (32, 32)][i % 5]
    dds(w, i, *size, 1, bad=(0, 0, 0, 0, 0, 1, 0, 2)[i % 8], texture=other)
    return [t, 0x8880, 1000 + i, 0x8890, i % 2]


VIEWS = "?DestroyViews@CTexture@Device3D@@AEAAXXZ"
CASES += [
    case(FIND, "ptr", numbers(find_staging, 80), fakes={PUSH: seen_push}, imports=LOCKIT),
    case(f"?CreateTexture{DEV}UEAAPEAVCTexture@2@PEBXK0W4Enum@ColorSpace@2@K@Z", "ptr", numbers(create_texture, 90),
         fakes={**DDS, INIT: initialized}),
    case("?AddTopMip@CTexture@Device3D@@QEAA_NPEBXI0W4Enum@ColorSpace@2@@Z", "bool", numbers(add_mip, 80),
         fakes={**DDS, REUSE: pooled}, observe={VIEWS: 1}),
]
DATA = [{"name": "D3D11TypeConverter", "size": 64}, {"name": "D3D11ClassificationConverter", "size": 8}]
