"""code/graphicstoolbox/device3d and its Direct3D 11 layer, over the fake objects of d3d11_com.py"""
import random
import struct

from d3d11_com import FAKES, new_object

rng = random.Random(11)
NS = "@Device3D@@"
DEV = "@CRenderDeviceD3D11@Device3D@@"
INSTANCE = "?ms_instance@CRenderDevice@Device3D@@1PEAV12@EA"
CONTEXT = "?g_d3dImmediateContext@Device3D@@3PEAUID3D11DeviceContext@@EA"
CONFIG, STATS = "?ms_instance@CRenderConfig@@1PEAV1@EA", "?ms_instance@CRenderStats@@0PEAV1@EA"
RECORDER = "?ms_instance@CFrameRecorder@@1PEAV1@EA"
ACCESS = "?ms_blockDeviceAccessCS@CRenderDevice@Device3D@@1JC"
FRAMES = "?D3D11FrameCounter@@3KA"
GUARD = "?$S2@?1??GetDeviceObject@Device3D@@YAAEAVIDeviceObject@2@XZ@4IA"
OBJECT = "?sDeviceObject@?1??GetDeviceObject@Device3D@@YAAEAVIDeviceObject@2@XZ@4V32@A"
VTABLE = 0x1825EEA80  # CRenderDeviceD3D11's: the symbol's class has two
SURFACE_VTABLE = "??_7CSurface@Device3D@@6B@"
VB, PTR = 0x8D0, "<Q"

MODELS = {
    "GetClientRect": lambda r: window_rect(r),
    "ShowWindow": lambda r: log(r, "ShowWindow", r.arg(0), r.i32(1)),
    "PostMessageA": lambda r: log(r, "PostMessageA", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2), r.arg(3)),
}


def log(r, *what):
    r.m.calls.append(what)
    return 1


def window_rect(r):
    """Windows are heap blocks: a flag for whether the call works, and the rectangle."""
    ok, *rect = struct.unpack("<5I", r.read(r.arg(0), 20))
    log(r, "GetClientRect", r.arg(0))
    r.write(r.arg(1), struct.pack("<4I", *rect))
    return ok


def f32(x):
    return struct.pack("<f", x)


def pick(*values):
    return rng.choice(values)


class Rig:
    """One device over fake objects, with everything the layer's functions look at."""

    def __init__(self, w, seed=0, immediate=True, device_fields=None, config=None):
        self.w, self.rng = w, random.Random(seed)
        self.context = new_object(w.m, "ID3D11DeviceContext")
        self.deferred = self.context if immediate else new_object(w.m, "ID3D11DeviceContext")
        self.d3d = new_object(w.m, "ID3D11Device", **(device_fields or {}))
        self.cache = w.alloc(0x998)
        self.stats, self.config = w.alloc(0x200), w.alloc(0x200)
        self.device = w.alloc(0x280)
        w.u64(self.device, VTABLE)
        w.u64(self.device + 0xA8, self.d3d)
        w.u64(self.device + 0xB0, self.deferred)
        w.u64(self.device + 0xB8, self.cache)
        w.u32(self.device + 0x4C, 0 if immediate else 1)
        for at in (0x1F8, 0x230):  # an empty std::deque
            proxy = w.alloc(16)
            w.u64(proxy, self.device + at)
            w.u64(self.device + at, proxy)
        w.u64(w.va(INSTANCE), self.device)
        w.u64(w.va(CONTEXT), self.context)
        w.u64(w.va(CONFIG), self.config)
        w.u64(w.va(STATS), self.stats)
        for at, value in (config or {}).items():
            w.u32(self.config + at, value)
        self.object = w.alloc(8)
        w.u64(self.object, self.device)
        if seed % 2:  # GetDeviceObject ran before
            w.u32(w.va(GUARD), 1)
            w.u64(w.va(OBJECT), self.device)

    def put(self, at, data):
        self.w.write(self.device + at, data)

    def fill_cache(self):
        """The state cache as after some use: views and buffers here and there, any state."""
        r, w = self.rng, self.w
        for at in range(0, 0x910, 8):
            if at not in (0x138, 0x330, 0x470, 0x5B0, 0x6F0, 0x870) and r.random() < 0.3:
                w.u64(self.cache + at, 0x1000 + r.randrange(6) * 0x10)
        for at in range(0x8F0, 0x994, 4):
            w.u32(self.cache + at, r.getrandbits(32) if r.random() < 0.7 else 0)
        for at in (0x13C, 0x330, 0x474, 0x5B4, 0x6F4, 0x874, 0x994):
            w.u16(self.cache + at, r.getrandbits(16))
        w.u8(self.cache + 0x996, r.getrandbits(1))

    def texture(self, desc=None, kind="ID3D11Texture2D", format=3, native=True, count=5, flags=0, slice=0xFFFFFFFF,
                array=1, multisampled=False, native_format=87, state=0, **fields):
        w = self.w
        t = w.alloc(0x120)
        if native:
            w.u64(t, new_object(w.m, kind, desc=desc or [64, 32, 4, 2, 87, 1, 0, 0, 40, 0, 0], state=state, **fields))
        w.u32(t + 8, format)
        w.u32(t + 0xC, count)
        w.u32(t + 0x14, native_format)
        w.u32(t + 0x18, array)
        w.u32(t + 0x1C, slice)
        w.u32(t + 0x24, flags)
        w.u8(t + 0x28, multisampled)
        for at in (0x60, 0x90, 0xC0, 0xF0):  # empty maps: the header's children are itself
            w.write(t + at, struct.pack("<QQQQI", t + at, t + at, 0, 0, 0))
        return t

    def views(self, t, at, entries):
        """A view map holding {key: view}, as an unbalanced tree."""
        w, nodes = self.w, []
        for key, view in sorted(entries.items()):
            n = w.alloc(0x30)
            w.u32(n + 0x18, 1)
            w.u32(n + 0x20, key)
            w.u64(n + 0x28, view)
            nodes.append(n)
        for a, b in zip(nodes, nodes[1:]):
            w.u64(a + 8, b)
            w.u64(b + 0x10, a)
        head = t + at
        w.u64(nodes[0] + 0x10, head)
        w.write(head, struct.pack("<QQQ", nodes[0], nodes[-1], nodes[0]))
        w.u32(head + 0x20, len(nodes))

    def surface(self, texture=0, count=3, level=0, slice=0xFFFFFFFF, read_only=False):
        s = self.w.alloc(0x30)
        self.w.u64(s, self.w.va(SURFACE_VTABLE))
        self.w.u32(s + 8, count)
        self.w.u32(s + 0x10, level)
        self.w.u32(s + 0x14, slice)
        self.w.u8(s + 0x18, read_only)
        self.w.u64(s + 0x20, texture)
        if texture:
            self.w.u64(s + 0x28, self.w.m.u64(texture))
        return s

    def pointer(self, value):
        """A smart pointer passed by value: its address."""
        return self.w.alloc(struct.pack("<Q", value))


def case(name, ret, inputs, observe=None, fakes=None, imports=None, **more):
    return {"name": name, "ret": ret, "inputs": inputs, "fakes": {**FAKES, **(fakes or {})}, "observe": observe or {},
            "imports": {**MODELS, **(imports or {})}, **more}


def with_device(fn, n=6, **options):
    """Inputs over a device: fn(rig) returns the arguments after `this`."""
    def make(seed):
        def setup(w):
            r = Rig(w, seed, **options)
            for at in range(0x118, 0x188, 4):
                r.put(at, f32(r.rng.choice((0.0, 0.5, 1.0, 640.0, 1080.5, 4096.0))))
            for at in (0xC8, 0x164, 0x1B8, 0x1C8, 0x1C9, 0x1D8):
                r.put(at, bytes([r.rng.getrandbits(1)]))
            r.put(0x1C4, struct.pack("<I", r.rng.getrandbits(5)))
            return [r.device, *fn(r)]
        return setup
    return [make(s) for s in range(n)]


OUT = b"\xCD" * 4
CASES = []

# --- device3denum.cpp, 63 formats and beyond
FORMATS = [[i] for i in (*range(66), 0x7FFFFFFF, 0xFFFFFFFF)]
CASES += [
    case("?GetSurfaceFormatBPP@Device3D@@YAIW4Enum@SurfaceFormat@1@@Z", "u32", FORMATS),
    case("?GetIsSurfaceSRGB@Device3D@@YA_NW4Enum@SurfaceFormat@1@@Z", "bool", FORMATS),
]


# --- the device's plain state
def plane(r):
    p = r.w.alloc(0x40)
    r.w.u16(p + 0x28, r.rng.choice((8, 12, 0x10 - 0x24 & 0xFFFF)))
    r.put(0x1D0, struct.pack("<Q", p))
    r.put(0x1E0, struct.pack("<4f", *(r.rng.random() for _ in range(4))))
    r.put(0x1D8, bytes([r.rng.getrandbits(1)]))


def set_plane(r):
    plane(r)
    return [r.w.alloc(struct.pack("<4f", *(r.rng.uniform(-9, 9) for _ in range(4))))]


def enable_plane(r):
    plane(r)
    return [r.rng.getrandbits(1)]


def get_plane(r):
    plane(r)
    return [r.w.alloc(16)]


def clear(r):
    return [r.rng.choice((0, 0x10, 0x13, 1, 2)), r.w.alloc(struct.pack("<4f", 0.25, 0.5, 0.75, 1)),
            ("f", r.rng.random()), r.rng.getrandbits(16)]


def shader_model(major, minor, *asked):
    def setup(w):
        r = Rig(w)
        r.put(0x1F0, struct.pack("<II", minor, major))
        return [r.device, *asked]
    return setup


def format_support(support, result, memory):
    def setup(w):
        r = Rig(w, device_fields={"desc": [support], "result": result})
        r.put(0x18, struct.pack("<Q", memory))
        return [r.device]
    return setup


CASES += [
    case(f"?_SetScissorTestEnabled{DEV}UEAAX_N@Z", "void", with_device(lambda r: [r.rng.getrandbits(1)], 4)),
    case(f"?_GetScissorTestEnabled{DEV}UEAA_NXZ", "bool", with_device(lambda r: [], 4)),
    case(f"?_SetScissorRect{DEV}UEAAXHHHH@Z", "void",
         with_device(lambda r: [r.rng.getrandbits(12) for _ in range(4)]) +
         with_device(lambda r: [r.rng.getrandbits(12) for _ in range(4)], 3, immediate=False)),
    case(f"?_GetScissorRect{DEV}UEAAXAEAH000@Z", "void", with_device(lambda r: [OUT] * 4)),
    case(f"?_SetViewport{DEV}UEAAXKKKK@Z", "void",
         with_device(lambda r: [r.rng.choice((0, 7, 1920, 0x80000001, 0xFFFFFFFF)) for _ in range(4)], 12)),
    case(f"?_GetViewport{DEV}UEAAXAEAK000@Z", "void", with_device(lambda r: [OUT] * 4)),
    case(f"?_GetDepthClipPlanes{DEV}UEAAXAEAM0@Z", "void", with_device(lambda r: [OUT] * 2)),
    case(f"?_SetDepthClipPlanes{DEV}UEAAXMM@Z", "void", with_device(lambda r: [("f", 0.1), ("f", 0.9)])),
    case(f"?SetViewportOffset{DEV}UEAAXMMMM@Z", "void",
         with_device(lambda r: [("f", 1.0), ("f", 2.0), ("f", 3.0), ("f", 4.0)], 2)),
    case(f"?GetViewportOffset{DEV}UEAAXAEAM000@Z", "void", with_device(lambda r: [OUT] * 4)),
    case(f"?UpdateViewport{DEV}AEAAXXZ", "void", with_device(lambda r: r.fill_cache() or [])),
    case(f"?_Clear{DEV}UEAAXKAEBV?$ndVec_tpl@M$03@@MK@Z", "void", with_device(clear, 12)),
    case(f"?_GetUserClipPlaneEnabled{DEV}UEBA_NXZ", "bool", with_device(lambda r: plane(r) or [], 4)),
    case(f"?_GetUserClipPlaneProvider{DEV}UEAAPEAVIShaderParameterProvider@@XZ", "ptr",
         with_device(lambda r: plane(r) or [], 2)),
    case(f"?_SetUserClipPlaneEnabled{DEV}UEAAX_N@Z", "void", with_device(enable_plane, 10)),
    case(f"?_SetUserClipPlane{DEV}UEAAXAEBV?$ndVec_tpl@M$03@@@Z", "void", with_device(set_plane, 10)),
    case(f"?_GetUserClipPlane{DEV}UEBA?AV?$ndVec_tpl@M$03@@XZ", "ptr", with_device(get_plane)),
    case(f"?LazyIsInFullscreen{DEV}UEAA_NXZ", "bool", with_device(lambda r: [], 4)),
    case(f"?GetNumberOfSamples{DEV}UEBAIXZ", "u32", with_device(lambda r: [], 4)),
    case(f"?IsMultithreadingSupported{DEV}UEAA_NXZ", "bool", with_device(lambda r: [])),
    case(f"?IsConcurrentCreatesSupported{DEV}UEAA_NXZ", "bool", with_device(lambda r: [])),
    case(f"?IsShaderModelSupported{DEV}UEAA_NKK@Z", "bool",
         [shader_model(a, b, c, d) for a in (10, 11, 3) for b in (0, 1) for c in (3, 4, 5, 6) for d in (0, 1, 2)]),
    case(f"?IsUAVSupported{DEV}UEAA_NXZ", "bool", [shader_model(a, 0) for a in (9, 10, 11, 12)]),
    case(f"?IsBC6BC7TextureSupported{DEV}UEAA_NXZ", "bool", [shader_model(a, 0) for a in (9, 10, 11, 12)]),
    case(f"?IsVirtualTextureSupported{DEV}UEAA_NXZ", "bool",
         [format_support(s, h, m) for s in (0, 0x20, 0xDF, 0xFF) for h in (0, 0x80004005, 0x80070057)
          for m in (0, 0x7FFFFFFF, 0x80000000, 0x100000000)]),
    case(f"?GetD3D11Device{DEV}UEAAPEAUID3D11Device@@XZ", "ptr", with_device(lambda r: [], 2)),
    case(f"?GetD3D11ImmediateDeviceContext{DEV}UEAAPEAUID3D11DeviceContext@@XZ", "ptr",
         with_device(lambda r: [], 2, immediate=False)),
    case(f"?_GetD3D11DeviceContext{DEV}UEAAPEAUID3D11DeviceContext@@XZ", "ptr",
         with_device(lambda r: [], 2) + with_device(lambda r: [], 2, immediate=False)),
    case(f"?GetStateCache{DEV}UEAAPEAUSStateCache@2@XZ", "ptr", with_device(lambda r: [], 2)),
    case("?GetDeviceObject@Device3D@@YAAEAVIDeviceObject@1@XZ", "ptr",
         [lambda w, s=s: Rig(w, s) and [] for s in range(3)]),
]


CASES += [case(f"?{n}{DEV}UE{c}A_NXZ", "bool", with_device(lambda r: [], 2)) for n, c in (
    *((f"Is{x}Supported", "A") for x in (
        "AlphaToCoverage", "HardwareShadowMapCompare", "DepthTexture", "VertexTextureFetch", "FloatingPointFiltering",
        "TextureArray", "10BitsARGBRTSurface", "10BitsARGBRTTexture", "Fetch4")),
    ("IsHDRMSAA2XSupported", "B"), ("IsHDRMSAA4XSupported", "B"), ("IsDepthTexture24Bits", "A"),
    ("IsWrapSupportedOnNonPow2", "A"), ("MustCorrectTexelToPixelMapping", "A"))]
CASES += [case(f"?{n}{DEV}UEAAXXZ", "void", with_device(lambda r: [], 2)) for n in ("Suspend", "Resume", "_EndFrame")]
CASES += [
    case(f"?SetWireframeMode{DEV}UEAAX_N@Z", "void", with_device(lambda r: [1], 2)),
    case(f"?IsRenderTargetValid{DEV}UEAA_NW4Enum@SurfaceFormat@2@@Z", "bool", with_device(lambda r: [63], 2)),
    case(f"?SetGammaRamp{DEV}UEAAHMMM@Z", "u32", with_device(lambda r: [("f", 1.0)] * 3, 2)),
]


def video_mode(override):
    def setup(w):
        r = Rig(w)
        r.put(0x68, bytes([override]))
        return [r.device]
    return setup


CASES += [case("?GetVideoMode@CRenderDevice@Device3D@@QEBAAEBUSVideoMode@2@XZ", "ptr", [video_mode(0), video_mode(1)])]


# --- SStateCache
def cached(fn=lambda r: [], n=20, **options):
    def make(seed):
        def setup(w):
            r = Rig(w, seed, **options)
            r.fill_cache()
            return [r.cache, *fn(r)]
        return setup
    return [make(s) for s in range(n)]


def stage(offset, slots):
    """A stage's own cache, with resource views in some of its slots, or in none."""
    def make(used):
        def setup(w):
            r = Rig(w)
            for i in used:
                w.u64(r.cache + offset + 8 + 8 * i, 0x1000 + 16 * i)
            w.u16(r.cache + offset + (0x1F0 if slots == 16 else 0x13C), 0x139)
            return [r.cache + offset, r.object]
        return setup
    picks = [(), (0,), (slots - 1,), (0, slots - 1), (2, 3, 5), tuple(range(slots))]
    return [make(u) for u in picks]


def uavs(offset, at):
    def make(flags):
        def setup(w):
            r = Rig(w)
            for i in range(8):
                w.u64(r.cache + offset + at + 8 * i, 0x2000 + 16 * i)
            w.u16(r.cache + offset + (0x1F0 if at == 0x178 else 0x17C), flags)
            return [r.cache + offset, r.object]
        return setup
    return [make(f) for f in (7, 0x107, 0x138, 0x11A, 0x3F, 0xFF38, 0xFE38, 0x100)]


def stream(r):
    i = r.rng.randrange(4)
    old = r.w.read(r.cache + VB + 8 * i, 8), r.w.read(r.cache + 0x8F0 + 4 * i, 4), r.w.read(r.cache + 0x900 + 4 * i, 4)
    buffer, stride, offset = struct.unpack("<QII", b"".join(old))
    change = r.rng.randrange(5)
    return [r.object, i, buffer + (change == 1) * 16, stride + (change == 2), offset + (change == 3), 0]


STAGE = "?$CShaderStatesCache@U?$SShaderStatesTraits@UID3D11{}Shader@@{}@Device3D@@@Device3D@@"
VS, GS = (STAGE.format(s, "$07$0O@$0BA@$0A@H") for s in ("Vertex", "Geometry"))
PS = STAGE.format("Pixel", "$0BA@$0O@$0BA@$07USPixelShaderExtraData@Device3D@@")
CS = STAGE.format("Compute", "$07$0O@$0BA@$07H")
ARG = "XAEAVIDeviceObject@2@@Z"


def stage_defaults(offset):
    def fn(w, seed):
        r = Rig(w, seed)
        r.fill_cache()
        return [r.cache + offset, r.object]
    return [lambda w, s=s: fn(w, s) for s in range(4)]


OBJECT_ARG = lambda r: [r.object]  # noqa: E731
CASES += [
    case(f"?SetVBFast@SStateCache{NS}QEAAXAEAVIDeviceObject@2@KPEAUID3D11Buffer@@KK_N@Z", "void", cached(stream, 40)),
    case(f"?Commit@SStateCache{NS}QEAA{ARG}", "void", cached(OBJECT_ARG, 60) + cached(OBJECT_ARG, 5, immediate=False)),
    case(f"?CommitRTVDSVVP@SStateCache{NS}QEAA{ARG}", "void", [
        lambda w, n=n, r=r: (lambda rig: (rig.fill_cache(), w.u8(rig.cache + 0x994, n | r << 4),
                                          [rig.cache, rig.object])[-1])(Rig(w, n)) for n in (5,) for r in (0, 3)]),
    case(f"?EnterComputeShaderMode@SStateCache{NS}QEAA{ARG}", "void", cached(OBJECT_ARG, 3)),
    case(f"?ExitComputeShaderMode@SStateCache{NS}QEAA{ARG}", "void", cached(OBJECT_ARG, 20)),
    case(f"?NoCommitDefaultState@SStateCache{NS}QEAAXXZ", "void", cached(n=6)),
    case(f"?CommitDefaultState@SStateCache{NS}QEAA{ARG}", "void", cached(OBJECT_ARG, 6)),
    case(f"?RebindResources@{VS}QEAA{ARG}", "void", stage(0, 8)),
    case(f"?RebindResources@{PS}QEAA{ARG}", "void", stage(0x140, 16)),
    case(f"?RebindResources@{GS}QEAA{ARG}", "void", stage(0x338, 8)),
    case(f"?Commit@{PS}QEAA{ARG}", "void", uavs(0x140, 0x178)),
    case(f"?Commit@{CS}QEAA{ARG}", "void", uavs(0x6F8, 0x138)),
    case(f"?CommitDefaultState@{VS}AEAA{ARG}", "void", stage_defaults(0)),
    case(f"?CommitDefaultState@{PS}AEAA{ARG}", "void", stage_defaults(0x140)),
    case(f"?CommitDefaultState@{GS}AEAA{ARG}", "void", stage_defaults(0x338)),
    case(f"?CommitDefaultState@{CS}AEAA{ARG}", "void", stage_defaults(0x6F8)),
]


# --- drawing
def draws(count, n=30):
    """The primitive type, then `count` numbers."""
    def fn(r):
        r.fill_cache()
        if r.rng.random() < 0.3:
            r.w.u32(r.cache + 0x988, r.rng.choice((2, 3, 4, 5, 10, 35, 36)))
        return [fn.types.pop(0) % 10, *(r.rng.randrange(1, 5000) for _ in range(count))]

    def make(i):
        def setup(w):
            fn.types = [i]
            r = Rig(w, i)
            return [r.device, *fn(r)]
        return setup
    return [make(i) for i in range(n)]


TYPE = "W4Enum@PrimitiveType@2@"
CASES += [
    case(f"?_DrawPrimitive{DEV}UEAAX{TYPE}KK@Z", "void", draws(2)),
    case(f"?_DrawIndexedPrimitive{DEV}UEAAX{TYPE}KKKKK@Z", "void", draws(5)),
    case(f"?_DrawInstancedIndexedPrimitive{DEV}UEAAX{TYPE}KKKKKK@Z", "void", draws(6)),
    case(f"?_DrawInstancedPrimitive{DEV}UEAAX{TYPE}KKK@Z", "void", draws(3)),
    case(f"?_Dispatch{DEV}UEAAXKKK@Z", "void",
         with_device(lambda r: r.fill_cache() or [r.rng.randrange(99) for _ in range(3)])),
    case(f"?_ResetStreamSource{DEV}UEAAXK@Z", "void", with_device(lambda r: r.fill_cache() or [r.rng.randrange(4)], 20)),
    case(f"?_UnbindShaderResources{DEV}UEAAXXZ", "void", with_device(lambda r: r.fill_cache() or [], 3)),
]


def dynamic(r):
    r.fill_cache()
    blend, stencil = struct.unpack("<I", r.w.read(r.cache + 0x990, 4))[0], struct.unpack("<I", r.w.read(r.cache + 0x98C, 4))[0]
    return [5, 0, r.w.alloc(struct.pack("<3I", stencil + r.rng.getrandbits(1), blend + r.rng.getrandbits(1), 9))]


def states(r):
    """Native states: null, those already in the cache, or new ones."""
    r.fill_cache()
    native = r.w.alloc(24)
    for i, (kind, at) in enumerate((("BlendState", 0x8C8), ("DepthStencilState", 0x8C0), ("RasterizerState", 0x8B8))):
        how = r.rng.randrange(3)
        if how:
            o = new_object(r.w.m, "ID3D11" + kind)
            r.w.u64(native + 8 * i, o)
            if how == 1:
                r.w.u64(r.cache + at, o)
    r.put(0xC0, struct.pack("<Q", native))
    return [0x123456789, 77, 3]


NATIVE = "?GetRenderStatesNative@CRenderStateCacheNative@@QEAAAEBUCRenderStatesNativeObjects@@_KAEBVCRenderStates@@@Z"
CASES += [
    case(f"?_ApplyRenderStatesDynamicOnly{DEV}UEAAX_KAEBVCRenderStates@@AEBVCRenderStatesDynamicValues@@@Z", "void",
         with_device(dynamic, 20)),
    case(f"?_ApplyRenderStates{DEV}UEAAX_KAEBVCRenderStates@@K@Z", "void", with_device(states, 40),
         fakes={NATIVE: lambda r: r.arg(0)}, observe={NATIVE: 3}),
]


# --- render targets
def targets(r, count=5, null=0.4, **options):
    """Sets the device's render targets and depth-stencil; returns the surfaces."""
    made = []
    for i in range(count + 1):
        s = 0
        if r.rng.random() >= null:
            t = r.texture(count=2, desc=[640, 480, 1, 1, 87, r.rng.choice((1, 4)), 0, 0, 40, 0, 0], format=pick_format(r, i == 5),
                          **options)
            s = r.surface(t, level=r.rng.randrange(3), read_only=bool(r.rng.getrandbits(1)))
        made.append(s)
        r.put(0x188 + 8 * i, struct.pack("<Q", s))
    return made


def pick_format(r, depth):
    return r.rng.choice((28, 29, 31, 32) if depth else (0, 3, 57))


def set_target(depth):
    def fn(r):
        old = targets(r)
        new = r.surface(r.texture(desc=[8, 8, 1, 1, 87, 8, 0, 0, 0, 0, 0]), count=r.rng.choice((1, 2)))
        i = 5 if depth else r.rng.randrange(5)
        if old[i] and r.rng.random() < 0.5:
            r.w.u32(old[i] + 8, 1)  # the last reference
        value = r.rng.choice((0, new, new, old[i] or new))
        if value:
            r.w.u32(value + 8, 1 if r.rng.random() < 0.2 else 2)  # 1 when it is set already: gone afterwards
        return [*([] if depth else [i]), r.pointer(value)]
    return fn


def get_target(depth):
    def fn(r):
        targets(r)
        return [r.w.alloc(8), *([] if depth else [r.rng.randrange(5)])]
    return fn


LOCKS = {"?Lock@AdaptiveLock@Gear@@QEAAXXZ": lambda r: 0, "?Unlock@AdaptiveLock@Gear@@QEAAXXZ": lambda r: 0}
POINTER = "V?$CSmartPtr@VCSurface@Device3D@@@@"
MAKE = "?NMalloc@CMemMng@@SAPEAXKK@Z"


def begin(r):
    r.fill_cache()
    targets(r)
    r.put(0x165, bytes([r.rng.randrange(4) > 0]))
    r.put(0x168, struct.pack("<I", r.rng.choice((0x10, 0x13, 1, 2, 3, 0x11, 0x12))))
    r.put(0x184, bytes([r.rng.getrandbits(8)]))
    return []


def forward(depth):
    def fn(w, seed):
        r = Rig(w, seed)
        return [r.object, *set_target(depth)(r)]
    return [lambda w, s=s: fn(w, s) for s in range(12)]


CASES += [
    case(f"?_SetRenderTarget{DEV}UEAAXK{POINTER}@Z", "void", with_device(set_target(False), 40), fakes=LOCKS,
         observe={n: 1 for n in LOCKS}),
    case(f"?_SetDepthStencil{DEV}UEAAX{POINTER}@Z", "void", with_device(set_target(True), 40), fakes=LOCKS,
         observe={n: 1 for n in LOCKS}),
    case(f"?SetRenderTarget@IDeviceObject{NS}QEAAXK{POINTER}@Z", "void", forward(False), fakes=LOCKS),
    case(f"?SetDepthStencil@IDeviceObject{NS}QEAAX{POINTER}@Z", "void", forward(True), fakes=LOCKS),
    case(f"?_GetRenderTarget{DEV}UEAA?A{POINTER}K@Z", "ptr", with_device(get_target(False), 10)),
    case(f"?_GetDepthStencil{DEV}UEAA?A{POINTER}XZ", "ptr", with_device(get_target(True), 6)),
    case(f"?FlushRenderTargetAndDepthStencil{DEV}AEAAXXZ", "void", with_device(begin, 24)),
    case(f"?_BeginFrame{DEV}UEAAXXZ", "void", with_device(begin, 40)),
    case(f"?_BeginComputeShader{DEV}UEAAXXZ", "void", with_device(begin, 8), fakes=LOCKS),
    case(f"?_EndComputeShader{DEV}UEAAXXZ", "void", with_device(lambda r: r.fill_cache() or [], 4),
         observe={f"?_EndFrame{DEV}UEAAXXZ": 1}),
]


# --- copies and resolves
def resolve(kind):
    def fn(r):
        r.put(0x128, struct.pack("<4f", r.rng.choice((0, 10.7)), r.rng.choice((0, 20.5)), 640, 360.9))
        source = r.surface(r.texture(multisampled=r.rng.random() < 0.6), count=r.rng.choice((1, 3)))
        dest = r.texture(native_format=r.rng.choice((87, 45, 55, 40, 20, 88, 99, 0, 1)))
        if kind == "Resolve":
            return [r.pointer(source), dest, r.rng.randrange(9), r.rng.randrange(9)]
        i = r.rng.randrange(5)
        r.put(0x188 + 8 * i, struct.pack("<Q", source))
        r.w.u32(source + 8, 1)
        return [dest if kind == "texture" else r.pointer(r.surface(dest, count=r.rng.choice((1, 2)))), i, 1]
    return fn


def pair(kind):
    def fn(r):
        make = (lambda: r.texture()) if kind == "texture" else (
            lambda: r.w.alloc(struct.pack("<QQQ", 0, 0, new_object(r.w.m, "ID3D11Buffer"))))
        a, b = make(), make()
        which = r.rng.randrange(6)
        return [0 if which == 0 else a, 0 if which == 1 else b]
    return fn


def buffer_part(r):
    a, b = pair("buffer")(r)
    return [a, r.rng.randrange(999), b]


def buffer_update(r):
    a, b = pair("buffer")(r)
    return [a, r.rng.randrange(999), b and r.w.alloc(64), r.rng.randrange(999)]


def texture_part(r):
    def make():
        volume = r.rng.getrandbits(1)
        desc = [128, 64, r.rng.randrange(1, 9), r.rng.randrange(1, 9), 87, 1, 0, 0, 0, 0, 0]
        return r.texture(kind="ID3D11Texture3D" if volume else "ID3D11Texture2D", desc=desc, flags=volume << 25)
    n = [r.rng.randrange(7) for _ in range(7)]
    return [make(), *n[:5], make(), *n[5:]]


def update_desc(r):
    f = [r.rng.getrandbits(1), r.rng.randrange(5), r.rng.getrandbits(1), *(r.rng.randrange(400) for _ in range(4)),
         r.rng.randrange(6)]
    return struct.pack("<8I", *f)


def update(member):
    def fn(r):
        native = [new_object(r.w.m, "ID3D11Texture2D", desc=[64, 64, r.rng.randrange(1, 9), 6, 87, 1, 0, 0, 0, 0,
                                                            r.rng.choice((0, 4, 0xFB, 0xFF))]) for _ in range(2)]
        if member:
            texture = r.texture(native=False)
            r.w.u64(texture, native[1])
            native[1] = texture
        return [*native, r.w.alloc(update_desc(r)), r.w.alloc(update_desc(r)), 1]
    return fn


def copy_rect(w, seed):
    r = Rig(w, seed)
    a, b, *rest = update(False)(r)
    textures = [r.texture(native=False) for _ in range(2)]
    w.u64(textures[0], a)
    w.u64(textures[1], b)
    return [*textures, *rest]


def depth_resolve(surface):
    def fn(r):
        targets(r)
        t = r.texture()
        return [r.pointer(r.surface(t, count=r.rng.choice((1, 2)))) if surface else t]
    return fn


def depth_nothing(r):
    return [r.pointer(r.rng.choice((0, r.surface(r.texture(), count=r.rng.choice((1, 2)))))), r.texture()]


STRUCTURED = "PEAVCStructuredBufferTypeless@2@"
DEPTH = f"?ResolveDepth{DEV}UEAAX"
CASES += [
    case(f"?Resolve{DEV}AEAAX{POINTER}PEAVCTexture@2@II@Z", "void", with_device(resolve("Resolve"), 40)),
    case(f"?_ResolveColor{DEV}UEAAXPEAVCTexture@2@K_N@Z", "void", with_device(resolve("texture"), 12)),
    case(f"?_ResolveColor{DEV}UEAAX{POINTER}K_N@Z", "void", with_device(resolve("surface"), 12)),
    case(f"{DEPTH}{POINTER}PEAVCTexture@2@@Z", "void", with_device(depth_nothing, 8)),
    case(f"{DEPTH}PEAVCTexture@2@@Z", "void", with_device(depth_resolve(False), 8),
         observe={f"{DEPTH}{POINTER}PEAVCTexture@2@@Z": 1}),
    case(f"{DEPTH}{POINTER}@Z", "void", with_device(depth_resolve(True), 8), observe={f"{DEPTH}PEAVCTexture@2@@Z": 2}),
    case(f"?CopyResource{DEV}UEAAXPEAVCTexture@2@0@Z", "void", with_device(pair("texture"), 12)),
    case(f"?Copy{DEV}UEAAX{STRUCTURED}0@Z", "void", with_device(pair("buffer"), 12)),
    case(f"?CopySubResource{DEV}UEAAX{STRUCTURED}I0@Z", "void", with_device(buffer_part, 12)),
    case(f"?UpdateSubResource{DEV}UEAAX{STRUCTURED}IPEBXI@Z", "void", with_device(buffer_update, 12)),
    case(f"?CopySubResource{DEV}UEAAXPEAVCTexture@2@IIIII0II@Z", "void", with_device(texture_part, 30)),
    case(f"?Update{DEV}QEAAXPEAUID3D11Texture2D@@0AEBUSTextureUpdateDesc@2@1_N@Z", "void",
         with_device(update(False), 60)),
    case(f"?CopyRect@CTexture{NS}QEAAXPEAV12@AEBUSTextureUpdateDesc@2@1_N@Z", "void",
         [lambda w, s=s: copy_rect(w, s) for s in range(30)]),
    case(f"?Unmap{DEV}QEAAXPEAUID3D11Buffer@@I@Z", "void",
         with_device(lambda r: [new_object(r.w.m, "ID3D11Buffer"), 3], 2)),
    case(f"?Unmap{DEV}QEAAXPEAUID3D11Texture2D@@I@Z", "void",
         with_device(lambda r: [new_object(r.w.m, "ID3D11Texture2D"), 7], 2)),
]


# --- textures and their views
KINDS = [("ID3D11Texture1D", [64, 4, 1, 28], 0), ("ID3D11Texture1D", [64, 4, 3, 28], 0)]
KINDS += [("ID3D11Texture2D", [64, 32, 4, array, 87, samples, 0, 0, 0, 0, 0], flags)
          for array in (1, 2, 6, 7, 12) for samples in (1, 4) for flags in (0, 1 << 24)]
KINDS += [("ID3D11Texture3D", [64, 32, 16, 4, 87], 1 << 25), ("ID3D11Buffer", [64], 0)]


def any_texture(r, kind):
    interface, desc, flags = kind
    return r.texture(kind=interface, desc=desc + [0] * (11 - len(desc)), flags=flags | r.rng.getrandbits(24),
                     format=r.rng.randrange(64), slice=r.rng.choice((0xFFFFFFFF, 0, 2, 17)), array=r.rng.randrange(1, 9),
                     native_format=r.rng.choice((87, 28, 45, 200)))


def view_data(r):
    return struct.pack("<5IB3x", r.rng.randrange(120), *(r.rng.choice((0, 1, 5, 15, 16, 300)) for _ in range(4)),
                       r.rng.getrandbits(1))


def key(data):
    fmt, mip, mips, first, count, read_only = struct.unpack("<5IB3x", data)
    k = (read_only & 1) << 8 | count & 0xFF
    for v in (first, mips, mip):
        k = k << 4 | v & 15
    return (k << 8 | fmt & 0xFF) & 0xFFFFFFFF


def view_of(kind, at):
    """GetXxxView(data): new, or found by its key in a map with others."""
    def make(i, how):
        def setup(w):
            r = Rig(w, i)
            t = any_texture(r, KINDS[i % len(KINDS)])
            data = view_data(r)
            if how:
                entries = {key(view_data(r)): new_object(w.m, f"ID3D11{kind}") for _ in range(4)}
                if how == 2:
                    entries[key(data)] = new_object(w.m, f"ID3D11{kind}")
                r.views(t, at, entries)
            return [t, w.alloc(data)]
        return setup
    return [make(i, how) for i in range(2 * len(KINDS)) for how in range(3)]


DEPTHS = (28, 29, 30, 31, 32)


def member(at=None):
    """A texture of each kind; with `at`, sometimes with that view already there."""
    def make(i, kept):
        def setup(w):
            r = Rig(w, i)
            t = any_texture(r, KINDS[i % len(KINDS)])
            if i < 5:
                w.u32(t + 8, DEPTHS[i])
            if kept:
                w.u64(t + at, 0x5550)
            return [t]
        return setup
    return [make(i, k) for i in range(2 * len(KINDS)) for k in ((0, 1) if at else (0,))]


def plus(inputs, *more):
    """The same inputs with more arguments: values, or functions of the world."""
    return [lambda w, f=f, i=i: [*f(w), *(m(w, i) if callable(m) else m for m in more)] for i, f in enumerate(inputs)]


TWO_D = [k for k in KINDS if k[0] == "ID3D11Texture2D"]


def textures_2d(n=8, count=5, reusable=False, maps=False, **fields):
    def make(i):
        def setup(w):
            r = Rig(w, i)
            r.put(0x188, bytes(0x30))
            t = r.texture(desc=[64 + i, 32 + i, 1 + i % 5, 1 + i % 3, 87, 1, 0, i % 4, 0, 0, 0], count=count,
                          native=i % 4 != 3 or not maps, slice=(0xFFFFFFFF, 0, 2)[i % 3], format=i, **fields)
            w.u8(t + 0x10, reusable and i % 2)
            if maps:
                for k, (at, kind) in enumerate(((0x60, "ShaderResource"), (0x90, "RenderTarget"), (0xC0, "DepthStencil"),
                                                (0xF0, "UnorderedAccess"))):
                    if (i + k) % 3:
                        r.views(t, at, {j * 7 + 1: new_object(w.m, f"ID3D11{kind}View") if j != 1 else 0
                                        for j in range(i % 4 + 1)})
                for at in range(0x38, 0x60, 8):
                    w.u64(t + at, 0x7770)
            return [t]
        return setup
    return [make(i) for i in range(n)]


def initialize(w, i):
    r = Rig(w, i, device_fields={"fail": i % 5 == 4})
    t = r.texture(native=False)
    flag = lambda: r.rng.getrandbits(1)  # noqa: E731
    return [t, 256, 128, 5, r.rng.choice((*range(27, 34), 3, 57, 0)), flag(), flag(), i % 6, 2, flag(), 2,
            r.rng.randrange(1, 9), flag()]


def initialize_volume(w, i):
    r = Rig(w, i, device_fields={"fail": i % 5 == 4})
    return [r.texture(native=False, flags=5), 64, 32, 16, 3, r.rng.randrange(63), i & 1, i >> 1 & 1, i >> 2 & 1]


def initialize_native(w, i):
    r = Rig(w)
    desc = [64, 32, 4, 1, (87, 45, 91, 200, 0, 28)[i % 6], (0, 1, 2, 8)[i % 4], 0, 0, 0x28, 0, 0]
    return [r.texture(native=False), new_object(w.m, "ID3D11Texture2D", desc=desc)]


def lock_texture(w, i):
    r = Rig(w, i)
    t = r.texture(desc=[64, 32, 4, 6, 87, 1, 0, i % 4, 0, 0, 0], slice=(0xFFFFFFFF, 0, 3)[i % 3],
                  pointer=0 if i % 7 == 6 else 0x9990)
    return [t, w.alloc(b"\xCD" * 0x30), i % 3, i >> 1 & 1]


CACHE = "?ms_renderTargetCache@CTexture@Device3D@@0PEAV12@EA"


def unlock_texture(w, i):
    r = Rig(w, i)
    volume = i & 1
    t = r.texture(desc=[64, 32, 4, 6, 87, 1, 0, 0, 0, 0, 0], kind="ID3D11Texture3D" if volume else "ID3D11Texture2D",
                  flags=volume << 25, slice=(0xFFFFFFFF, 0, 3)[i % 3])
    lock = w.alloc(b"\xCD" * 0x30)
    w.u64(lock + 0x20, r.texture(count=2) if i % 4 > 1 else 0)
    w.u64(w.va(CACHE), 0x1230 if i % 8 > 3 else 0)
    return [t, lock, i % 5]


def box(w, i):
    return w.alloc(struct.pack("<3i", i, 2 * i, 3 * i + 1))


def numbers(fn, n):
    return [lambda w, i=i: fn(w, i) for i in range(n)]


T = f"@CTexture{NS}"
DATA_ARG = "AEBUSTextureResourceViewData@@@Z"
REUSE = f"?AddReusableTexture{DEV}QEAAXAEAVCTexture@2@@Z"
TYPELESS = [[i] for i in range(100)]
CASES += [
    case(f"?AddRef{T}QEAAXXZ", "void", textures_2d(2)),
    case(f"?Release{T}QEAAXXZ", "void", textures_2d(4, count=2) + textures_2d(16, count=1, maps=True, reusable=True),
         fakes={REUSE: lambda r: 0}, observe={REUSE: 2}),
    case(f"??0CTexture{NS}QEAA@XZ", "ptr", [lambda w: [w.alloc(b"\xCD" * 0x120)]]),
    case(f"??1CTexture{NS}QEAA@XZ", "void", textures_2d(12, maps=True)),
    case(f"?DestroyViews{T}AEAAXXZ", "void", textures_2d(12, maps=True)),
    case(f"?Initialize{T}QEAAXKKKW4Enum@SurfaceFormat@2@_N1W43MultiSampleType@2@I1HI1@Z", "void", numbers(initialize, 60)),
    case(f"?InitializeVolumeTexture{T}QEAAXKKKKW4Enum@SurfaceFormat@2@_N11@Z", "void", numbers(initialize_volume, 24)),
    case(f"?Initialize{T}QEAAXPEAUID3D11Texture2D@@@Z", "void", numbers(initialize_native, 12)),
    case(f"?Lock{T}QEAA_NAEAUSTextureLock@2@K_N@Z", "bool", numbers(lock_texture, 40)),
    case(f"?Unlock{T}QEAAXAEAUSTextureLock@2@K@Z", "void", numbers(unlock_texture, 24)),
    case(f"?GetSize{T}QEAAXAEAK0@Z", "void", plus(textures_2d(), *[lambda w, i: w.alloc(4)] * 2)),
    case(f"?GetSize{T}QEAAXAEAK00@Z", "void", plus(member(), *[lambda w, i: w.alloc(4)] * 3)),
    case(f"?GetFormat{T}QEAA?AW4Enum@SurfaceFormat@2@XZ", "u32", [
        lambda w, f=f: [Rig(w).texture(native_format=f)] for f in range(101)]),
    case(f"?GetNbMips{T}QEAAHXZ", "u32", member()),
    case(f"?CopyBox{T}QEAAXPEBXV?$ndVec_tpl@H$02@@1KK@Z", "void",
         plus(textures_2d(kind="ID3D11Texture3D"), 0x7000, box, lambda w, i: box(w, i + 50), 64, 4096)),
    case(f"?GetShaderResourceView{T}AEAAPEAUID3D11ShaderResourceView@@{DATA_ARG}", "ptr",
         view_of("ShaderResourceView", 0x60)),
    case(f"?GetRenderTargetView{T}AEAAPEAUID3D11RenderTargetView@@{DATA_ARG}", "ptr", view_of("RenderTargetView", 0x90)),
    case(f"?GetDepthStencilView{T}AEAAPEAUID3D11DepthStencilView@@{DATA_ARG}", "ptr", view_of("DepthStencilView", 0xC0)),
    case(f"?GetUnorderedAccessView{T}AEAAPEAUID3D11UnorderedAccessView@@{DATA_ARG}", "ptr",
         view_of("UnorderedAccessView", 0xF0)),
    case(f"?GetShaderResourceView{T}QEAAPEAUID3D11ShaderResourceView@@XZ", "ptr", member(0x38)),
    case(f"?GetShaderResourceView{T}QEAAPEAUID3D11ShaderResourceView@@K@Z", "ptr", plus(member(), 2)),
    case(f"?GetRenderTargetView{T}QEAAPEAUID3D11RenderTargetView@@XZ", "ptr", member(0x40)),
    case(f"?GetDepthStencilView{T}QEAAPEAUID3D11DepthStencilView@@XZ", "ptr", member(0x48)),
    case(f"?GetDepthStencilReadOnlyView{T}QEAAPEAUID3D11DepthStencilView@@XZ", "ptr", member(0x50)),
    case(f"?GetUnorderedAccessView{T}QEAAPEAUID3D11UnorderedAccessView@@XZ", "ptr", member(0x58)),
    case(f"?GetUnorderedAccessView{T}QEAAPEAUID3D11UnorderedAccessView@@K@Z", "ptr", plus(member(), 3)),
]


def dimension(w, i):
    kind, desc, flags = KINDS[i % len(KINDS)]
    o = new_object(w.m, kind, desc=desc + [0] * (11 - len(desc)), state=0)
    return [o, i & 1, w.alloc(b"\xCD" * 12)]


def srv_desc(w, i):
    data = struct.pack("<5IB3x", 87, i % 3, (0, 4)[i % 2], 5, 6, 0)
    return [w.alloc(data), i % 13, w.alloc(b"\xCD" * 24)]


CASES += [
    case("?GetTextureDimensionInfo@ResourceViewHelpers@@YA_NPEAUID3D11Resource@@_NAEAUSTextureDimensionInfo@@@Z", "bool",
         numbers(dimension, 2 * len(KINDS))),
    case("?FillSRVDesc@ResourceViewHelpers@@YAXAEBUSTextureResourceViewData@@W4D3D_SRV_DIMENSION@@"
         "AEAUD3D11_SHADER_RESOURCE_VIEW_DESC@@@Z", "void", numbers(srv_desc, 26)),
]


# --- surfaces
def surface_view(w, i):
    r = Rig(w, i)
    t = r.texture(desc=[64, 32, 4, 1 + i % 3, 87, 1 + i % 2, 0, 0, 0, 0, 0], format=i, slice=(0xFFFFFFFF, 4)[i % 2])
    return [r.surface(t, level=i % 4, slice=(0xFFFFFFFF, 0, 3)[i % 3])]


def surface_from(*rest):
    def fn(w, i):
        r = Rig(w, i)
        return [w.alloc(8), r.texture(native=i % 3 != 2), *(x + i for x in rest)]
    return numbers(fn, 6)


def surface_new(w, i):
    r = Rig(w, i, device_fields={"fail": i % 3 == 2})
    s = r.surface()
    w.write(s + 0x10, struct.pack("<II", 7, 8))
    return [s, 640, 480, (57, 29, 0)[i % 3], i & 1, i % 6, 3, i >> 1 & 1]


def delete_surface(w, i):
    """Freed, as `delete` does. (Without the free, the original leaves the base's vtable in the dead object; clang drops
    that store, as nothing may read it.)"""
    r = Rig(w, i)
    return [r.surface(r.texture(count=1 + i % 4 // 2) if i < 6 else 0, count=0), 1 + i % 2 * 2]


def native_of(w, i):
    r = Rig(w, i)
    s = [r.surface(r.texture()), 0, r.surface(), r.surface(r.texture(), count=1), r.surface(r.texture(native=False)),
         r.surface(count=1)][i]
    return [r.pointer(s)]


MADE = f"@Device3D@@YA?A{POINTER}PEAVCTexture@1@"
CASES += [
    case(f"??0CSurface{NS}QEAA@XZ", "ptr", [lambda w: [w.alloc(b"\xCD" * 0x30)]]),
    case(f"??_GCSurface{NS}UEAAPEAXI@Z", "ptr", numbers(delete_surface, 8)),
    case(f"?Initialize@CSurface{NS}QEAAXIIW4Enum@SurfaceFormat@2@_NW43MultiSampleType@2@I1@Z", "void",
         numbers(surface_new, 12)),
    case(f"?GetSize@CSurface{NS}QEAAXAEAI0@Z", "void", plus(numbers(surface_view, 4), *[lambda w, i: w.alloc(4)] * 2)),
    case(f"?GetRenderTargetView@CSurface{NS}QEBAPEAUID3D11RenderTargetView@@XZ", "ptr", numbers(surface_view, 24)),
    case(f"?CreateSurfaceFromTexture{MADE}I@Z", "ptr", surface_from(1)),
    case(f"?CreateSurfaceFromTexture{MADE}I_N@Z", "ptr", surface_from(1, 0)),
    case(f"?CreateSurfaceFromTexture{MADE}W4Enum@CubeMapFace@1@I@Z", "ptr", surface_from(0, 2)),
    case(f"?GetSurfaceLevel{T}QEAA?A{POINTER}I@Z", "ptr", [
        lambda w, i=i: (lambda r: [r.texture(native=i != 2), w.alloc(8), i])(Rig(w)) for i in range(3)]),
    case(f"?GetSurfaceLevel{T}QEAA?A{POINTER}W4Enum@CubeMapFace@2@I@Z", "ptr", [
        lambda w, i=i: (lambda r: [r.texture(native=i != 2), w.alloc(8), i, 3])(Rig(w)) for i in range(3)]),
    case(f"?GetNativeResource@CSurfaceHelpers@@SAPEAUID3D11Texture2D@@{POINTER}@Z", "ptr", numbers(native_of, 6)),
]


# --- vertex and index buffers
FLAGS = (0, 1, 2, 4, 5, 8, 0x10, 0x14, 0x20, 0x24, 0x25, 0x34)


def make_buffer(index, form):
    def fn(w, i):
        r = Rig(w, i, device_fields={"fail": (0, 1, 2, 3)[i // len(FLAGS) % 4]})
        flags = FLAGS[i % len(FLAGS)]
        b = w.alloc(b"\xCD" * 0x78)
        if index:
            w.u64(b, 0)
        if form == "data":  # the private one
            return [b, w.alloc(struct.pack("<QII", (0, 0x8880)[i % 2], 1, 2)) if i % 5 else 0, 1000 + i, flags]
        if form == "pointer":
            return [b, 0x8880, 1000 + i, 0, flags]
        return [b, 100 + i, *(() if index else (12,)), flags]
    return numbers(fn, 4 * len(FLAGS))


def buffer(r, index, lock_type, usage=0, pointer=0x9990, locked=None):
    b = r.w.alloc(0x78)
    main = new_object(r.w.m, "ID3D11Buffer", desc=[64, usage, 1, 0, 0, 0], pointer=pointer)
    staging = new_object(r.w.m, "ID3D11Buffer", desc=[64, 3, 0, 0x20000, 0, 0], pointer=pointer)
    r.w.u64(b + (0x10 if index else 8), main)
    r.w.u64(b + 0x30, staging)
    r.w.u32(b + (0x18 if index else 0x14), 32 if index else 64)
    r.w.u32(b + (0x1C if index else 0x18), lock_type)
    if locked is not None:
        data = r.w.alloc(bytes(range(64)))
        r.w.write(b + 0x20, struct.pack("<QII", data, locked, 64 << 6))
    return b


def lock_buffer(index):
    def fn(w, i):
        r = Rig(w, i)
        b = buffer(r, index, 0xFFFFFFFF, usage=i % 3, pointer=0 if i % 7 == 6 else 0x9990, locked=(None, 0, 64)[i % 3])
        return [b, i * 4, 8, w.alloc(b"\xCD" * 8), (0, 1, 4, 5, 2, 1)[i % 6]]
    return numbers(fn, 42)


def unlock_buffer(index):
    return numbers(lambda w, i: [buffer(Rig(w, i), index, (0, 1, 4, 5, 2, 0xFFFFFFFF)[i % 6], locked=i)], 12)


def bind(index):
    def fn(w, i):
        r = Rig(w, i)
        r.fill_cache()
        b = buffer(r, index, 0)
        native = w.m.u64(b + (0x10 if index else 8))
        if i % 2:
            w.u64(r.cache + (0x8B0 if index else VB + 8 * (i % 4)), native)
        if index:
            return [b, r.object]
        stride, offset = (struct.unpack("<I", w.read(r.cache + at + 4 * (i % 4), 4))[0] for at in (0x8F0, 0x900))
        return [b, r.object, i % 4, offset + (i % 3 == 2), stride + (i % 5 == 4)]
    return numbers(fn, 24)


SUB = "PEBUD3D11_SUBRESOURCE_DATA@@"
for cls, index in (("CVertexBuffer", False), ("CIndexBuffer", True)):
    B, flag = f"@{cls}{NS}", f"W4Enum@{cls[1:]}CreationFlag@@@Z"
    CASES += [
        case(f"?Initialize{B}AEAAX{SUB}K{flag}", "void", make_buffer(index, "data")),
        case(f"?Initialize{B}QEAAXPEBXK_N{flag}", "void", make_buffer(index, "pointer")),
        case(f"?Initialize{B}QEAAXK{'' if index else 'K'}{flag}", "void", make_buffer(index, "count")),
        case(f"?Lock{B}QEAA_NKKPEAPEAXW4Enum@LockType@2@@Z", "bool", lock_buffer(index)),
        case(f"?Unlock{B}QEAAXXZ", "void", unlock_buffer(index)),
    ]
CASES += [
    case(f"?Lock@CVertexBuffer{NS}AEAA_NPEAUID3D11Buffer@@KPEAPEAXW4D3D11_MAP@@@Z", "bool", numbers(
        lambda w, i: [0, new_object(w.m, "ID3D11Buffer", pointer=(0x9990, 0)[i % 3 == 2]), Rig(w) and 4 * i,
                      w.alloc(b"\xCD" * 8), 1 + i % 6], 12)),
    *[case(f"?CreateViews@{c}{NS}AEAAXK_N@Z", "void", numbers(
        lambda w, i, x=x: (lambda r: [buffer(r, x, 0), 1003 + 5 * i, i & 1])(Rig(w, i)), 6))
      for c, x in (("CVertexBuffer", False), ("CIndexBuffer", True))],
    case(f"?SetStreamSource@CVertexBuffer{NS}QEAAXAEAVIDeviceObject@2@KKK@Z", "void", bind(False)),
    case(f"?SetIndices@CIndexBuffer{NS}QEAAXAEAVIDeviceObject@2@@Z", "void", bind(True)),
]


def layout(count=1, bound=False):
    def fn(w, i):
        r = Rig(w, i)
        r.fill_cache()
        o = new_object(w.m, "ID3D11InputLayout")
        d = w.alloc(struct.pack("<QI4xQ", w.va("??_7CVertexDeclaration@Device3D@@6B@"), count, o))
        if i % 2:
            w.u64(r.cache + 0x8A8, o)
        return [d, r.object] if bound else [d]
    return numbers(fn, 6)


D = f"@CVertexDeclaration{NS}UEAAX"
CASES += [
    case(f"?Set{D}AEAVIDeviceObject@2@@Z", "void", layout(bound=True)),
    case(f"?AddRef{D}XZ", "void", layout()),
    case(f"?Release{D}XZ", "void", layout() + layout(2)),
]


# --- swap chains and window modes
WINDOW = "?GetWindowResolution{}@CRenderConfig@@QEBAKXZ"
RESOLUTION = "?GetResolution{}@CRenderConfig@@QEBAKXZ"
ALLOWED = {WINDOW.format("X"): lambda r: 1600, WINDOW.format("Y"): lambda r: 900,
           RESOLUTION.format("X"): lambda r: 1920, RESOLUTION.format("Y"): lambda r: 1080}
RESULTS = (0, 0x887A0005, 0x887A0007, 0x087A0001, 0x80004005)
REFRESH, FULLSCREEN, BORDERLESS, TRIPLE = 0x40, 0x28, 0x30, 0x1BC


def window(w, width=1920, height=1080, ok=1):
    return w.alloc(struct.pack("<5I", ok, 10, 20, 10 + width, 20 + height))


def back_buffer(r):
    return new_object(r.w.m, "ID3D11Texture2D", desc=[1920, 1080, 1, 1, 87, 1, 0, 0, 0x28, 0, 0])


def chain(r, count=1, made=True, size=(1920, 1080), refresh=60, state=0, result=0, output=True, buffer=True, where=None):
    """One CSwapChain's bytes."""
    w = r.w
    if not made:
        return struct.pack("<IIQQQQQ", count, 0, 0, 0, 0, window(w) if where is None else where, 0)
    out = new_object(w.m, "IDXGIOutput") if output else 0
    c = new_object(w.m, "IDXGISwapChain", desc=[*size, refresh, 1, 87, 0, 0, 1, 0, 0x60, 1], state=state, result=result,
                   output=out, pointer=back_buffer(r) if buffer else 0)
    texture = r.texture(count=2)
    return struct.pack("<IIQQQQQ", count, 0, c, texture, r.surface(texture, count=1),
                       window(w) if where is None else where, new_object(w.m, "IDXGIOutput"))


def chains(r, *items):
    data = r.w.alloc(b"".join(items) + bytes(0x30 * 2)) if items else 0
    r.put(0x268, struct.pack("<QII", data, len(items), (len(items) + 1) << 6 if items else 0))
    return data


def presenting(w, seed=0, size=(1920, 1080), by_window=False, config=None, fail=0, buffer=True, main=0x4440):
    """A device that is up: factory, video mode, swap chain description, windows."""
    r = Rig(w, seed, config={REFRESH: 60, FULLSCREEN: 0, BORDERLESS: 0, **(config or {})})
    factory = new_object(w.m, "IDXGIFactory", fail=fail, pointer=back_buffer(r) if buffer else 0,
                         output=new_object(w.m, "IDXGIOutput"))
    r.factory = factory
    r.put(0xA0, struct.pack("<Q", factory))
    r.put(0x28, struct.pack("<II", *size))
    r.put(0xD0, struct.pack("<11IIQ3I", *size, 60, 1, 87, 0, 0, 1, 0, 0x60, 1, 0, 0x6660, 1, 0, 2))
    r.put(0x118, struct.pack("<QQ", main, 0x5550))
    r.put(0x1B9, bytes([by_window]))
    r.put(0xCC, struct.pack("<I", 1))
    r.put(0x98, struct.pack("<Q", w.alloc(16)))
    return r


def resize_case(*items, **options):
    def setup(w):
        r = presenting(w, **options)
        chains(r, *(chain(r, **i) for i in items))
        return [r.device]
    return setup


SAME, SMALL = {}, {"size": (1280, 720)}
RESIZES = [
    resize_case(), resize_case(SAME), resize_case({"count": 0, **SMALL}), resize_case({"made": False}),
    resize_case({**SMALL, "where": 0}), resize_case(SMALL), resize_case({"size": (1920, 720)}), resize_case({"refresh": 59}),
    resize_case({**SMALL, "state": 1}), resize_case(SMALL, buffer=False), resize_case({**SMALL, "output": False}),
    resize_case(SAME, SMALL, {"made": False}, {"refresh": 30, "state": 1}, seed=1),
    resize_case(SAME, SMALL, by_window=True), resize_case({"size": (1919, 1080)}, size=(1, 1), by_window=True),
]


def closed_window(w):
    r = presenting(w, by_window=True)
    chains(r, chain(r, size=(1, 1), where=window(w, ok=0)), chain(r, size=(1, 1)))
    return [r.device]


def new_surface(w, i):
    r = presenting(w, i, by_window=i % 2, size=(1280, 1024), fail=i == 5, buffer=i != 4)
    item = {} if i == 3 else {"made": False, "where": window(w, 800 + i, 600)}
    data = chains(r, chain(r), chain(r, **item))
    if i == 6:  # with what an earlier one left behind
        old = chain(r)
        w.write(data + 0x30 + 0x10, old[0x10:0x20])
        w.write(data + 0x30 + 0x28, old[0x28:])
    return [r.device, w.alloc(8), 1]


def resized(w, i):
    r = presenting(w, config={TRIPLE: i & 1})
    chains(r, *([] if i == 5 else [chain(r), chain(r, count=0), chain(r, made=False), chain(r, where=0), chain(r, count=3)]))
    return [r.device]


def released(w, i):
    r = presenting(w)
    items = [chain(r, count=1 + i % 2), chain(r, made=i < 4, count=1 + i % 2)]
    chains(r, *items)
    return [r.device, i >> 1 & 1]


def handles(w, i):
    """GetSwapChain: known windows, freed slots, room in the vector or none."""
    r = presenting(w, by_window=i & 1)
    windows = [window(w), window(w)]
    kinds = [[], [1, 1], [1, 0], [0, 1], [2, 0, 1]][i // 6 % 5]
    chains(r, *(chain(r, count=c, where=windows[k % 2]) for k, c in enumerate(kinds)))
    if i % 3 == 0 and kinds:  # full
        r.w.u32(r.device + 0x274, len(kinds) << 6)
    return [r.device, (0, windows[0], windows[1], 0x7770, 0x5550, 0)[i % 6]]


def fullscreen(w, i):
    """The swap chain's state against the device's."""
    r = presenting(w, by_window=i == 0, main=0 if i % 5 == 4 else 0x4440)
    r.fill_cache()
    r.put(0xC8, bytes([i & 1]))
    if i:
        chains(r, chain(r, made=i != 1, state=i >> 1 & 1, result=0x80004005 if i % 7 == 6 else 0, output=i % 3 != 2))
    return [r.device]


def reset(w, i):
    r = presenting(w, size=(640, 480), config={FULLSCREEN: 2 * (i & 1), REFRESH: 75}, main=0 if i == 3 else 0x4440)
    r.put(0xC8, bytes([i >> 1 & 1]))
    chains(r, chain(r, made=i != 5), chain(r, made=False), chain(r))
    return [r.device]


def ready(w, i):
    r = presenting(w)
    level = i % 4
    r.put(0xCC, struct.pack("<I", level))
    results = [RESULTS[i // 4 % 5], RESULTS[i // 3 % 5]]
    chains(r, *([] if i > 36 else [chain(r, made=False), chain(r, result=results[0]), chain(r, result=results[1])]))
    return [r.device]


def access(a, b):
    def setup(w):
        w.u32(w.va(ACCESS), a)
        return [a, b]
    return setup


CASES += [
    case("?SetDeviceAccess@CRenderDevice@Device3D@@SAXW4Enum@RTBlock@2@0@Z", "void", [access(2, 1), access(0, 3)]),
    case(f"?ResizeSwapChainSurfaces{DEV}QEAAXXZ", "void", [*RESIZES, closed_window]),
    case(f"?GetSwapChainSurface{DEV}UEAA?A{POINTER}I@Z", "ptr", numbers(new_surface, 8)),
    case(f"?OnResizeSwapChainSurfaces{DEV}UEAAXXZ", "void", numbers(resized, 6)),
    case(f"?ReleaseSwapChain{DEV}UEAAXI@Z", "void", numbers(released, 8)),
    case(f"?GetSwapChain{DEV}UEAAIPEAX@Z", "u32", numbers(handles, 60)),
    case(f"?UpdateIsInFullscreen{DEV}QEAAXXZ", "void", numbers(fullscreen, 24)),
    case(f"?IsInFullscreen{DEV}UEAA_NXZ", "bool", numbers(fullscreen, 8)),
    case(f"?ResetDevice{DEV}UEAA_NXZ", "bool", numbers(reset, 8), fakes=ALLOWED),
    case(f"?GetReadyLevel{DEV}UEAA?AW4EReadyLevel@2@XZ", "u32", numbers(ready, 40)),
]


def copy_chain(w, i):
    r = presenting(w)
    a, b = w.alloc(chain(r, made=i & 1)), w.alloc(chain(r, made=i & 2, count=3))
    return [a, a if i == 4 else b]


CASES.append(case(f"??4CSwapChain{DEV}QEAAAEAV012@AEBV012@@Z", "ptr", numbers(copy_chain, 5)))


# --- the window's style
def style(r):
    return log(r, "GetWindowLongA", r.arg(0), r.i32(1)) and 0x14CF0000 + (r.i32(1) & 0xFF)


def adjust(r):
    rect = struct.unpack("<4i", r.read(r.arg(0), 16))
    log(r, "AdjustWindowRectEx", rect, *(r.arg(i) & 0xFFFFFFFF for i in (1, 2, 3)))
    r.write(r.arg(0), struct.pack("<4i", rect[0] - 8, rect[1] - 31, rect[2] + 8, rect[3] + 9))
    return 1


def monitor(r):
    size = struct.unpack("<I", r.read(r.arg(1), 4))[0]
    log(r, "GetMonitorInfoA", r.arg(0), size)
    r.write(r.arg(1) + 4, struct.pack("<4i", 1920, 100, 1920 + 2560, 100 + 1440))
    return 1


STYLE_IMPORTS = {
    "GetWindowLongA": style, "AdjustWindowRectEx": adjust, "GetMonitorInfoA": monitor,
    "SetWindowLongA": lambda r: log(r, "SetWindowLongA", r.arg(0), r.i32(1), r.arg(2) & 0xFFFFFFFF),
    "SetWindowPos": lambda r: log(r, "SetWindowPos", r.arg(0), r.arg(1), *(r.arg(i) & 0xFFFFFFFF for i in range(2, 7))),
    "MonitorFromWindow": lambda r: log(r, "MonitorFromWindow", r.arg(0), r.arg(1) & 0xFFFFFFFF) and 0x3330,
}
DESKTOP = "?ms_monitorResolution{}@CRenderCaps@@1IA"


def borderless(w, i):
    """Every state of: full screen, borderless wanted and there, just out of full screen, a resize due, allowed."""
    r = presenting(w, config={FULLSCREEN: i & 1, BORDERLESS: i >> 1 & 1})
    r.put(0x278, bytes([i >> 2 & 1, i >> 3 & 1, i >> 4 & 1, i >> 5 & 1]))
    big = i >> 6 & 1
    w.u32(w.va(DESKTOP.format("X")), 4000 if big else 1500)
    w.u32(w.va(DESKTOP.format("Y")), 4000 if big else 800)
    return [r.device]


ROOM = f"?UpdateIsBorderless{DEV}QEAAXXZ"
CASES.append(case(ROOM, "void", numbers(borderless, 128), fakes=ALLOWED, imports=STYLE_IMPORTS))


# --- video mode
DISPLAYS = []


def next_display(r):
    i = r.arg(1) & 0xFFFFFFFF
    log(r, "EnumDisplayDevicesA", r.arg(0), i, struct.unpack("<I", r.read(r.arg(2), 4))[0], r.arg(3) & 0xFFFFFFFF)
    displays = struct.unpack("<8I", r.read(r.m.vas_displays, 32))
    if i >= 4 or not displays[2 * i]:
        return 0
    r.write(r.arg(2) + 4, b"DISPLAY%d\0" % i)
    r.write(r.arg(2) + 0xA4, struct.pack("<I", 0 if displays[2 * i] >> 31 else 5))
    return 1


def display_settings(r):
    i = r.cstr(0)[-1] - 48
    log(r, "EnumDisplaySettingsA", r.cstr(0), r.i32(1), struct.unpack("<2H", r.read(r.arg(2) + 0x24, 4)))
    r.write(r.arg(2) + 0x6C, r.read(r.m.vas_displays + 8 * i, 8))
    return 1


VIDEO_IMPORTS = {"EnumDisplayDevicesA": next_display, "EnumDisplaySettingsA": display_settings}
SCREENS = [(), (1920, 1080), (1920, 1080, 1080, 1920), (2560, 1440, 1920 | 1 << 31, 1200), (3840, 2160, 1280, 1024, 1, 1)]
EXCLUSIVE = "?SetExclusiveFullscreen@NomadMessageBox@@YAX_N@Z"


def platform(w, i):
    """CPlatformContext"""
    c = bytearray(0x40)
    c[0x10], c[0x11], c[0x12], c[0x28] = i & 1, i >> 1 & 1, i >> 2 & 1, i >> 3 & 1
    struct.pack_into("<Q", c, 0x20, 0x8880)
    struct.pack_into("<f", c, 0x2C, 1.6)
    return w.alloc(bytes(c))


def video(w, i):
    r = presenting(w, config={TRIPLE: i >> 2 & 1})
    r.fill_cache()
    w.m.vas_displays = w.alloc(struct.pack("<8I", *(SCREENS[i % 5] + (0,) * 8)[:8]))
    r.put(0xD0, bytes(range(1, 0x49)))  # all of the description is set again
    if i % 3:
        r.put(0x100, bytes(8))  # but for the window, unless there is none yet
    return r, [r.device, 1280, 720, 75, platform(w, i), i % 6, i % 4]


def multisampling(w, i):
    r = presenting(w)
    d = new_object(w.m, "ID3D11Device", desc=[(0, 1, 4, 17)[i % 4], (3, 1, 4, 32)[i // 4 % 4]], result=E if i > 80 else 0)
    r.put(0xA8, struct.pack("<Q", d))
    return [r.device, 1280, 720, 0, i % 7, i % 5]


def again(w, i):
    r, args = video(w, i)
    chains(r, chain(r, state=i & 1))
    return args


E = 0x80070057
MULTI = f"?DetectMultiMonitorAndWidescreen@CRenderDevice{NS}IEAAXAEBVCPlatformContext@@@Z"
MODE = "AEBVCPlatformContext@@W4Enum@MultiSampleType@2@I@Z"
CASES += [
    case(f"?SetupVideoMode{DEV}AEAAXKKK{MODE}", "void", numbers(lambda w, i: video(w, i)[1], 40),
         fakes={EXCLUSIVE: lambda r: log(r, "SetExclusiveFullscreen", r.arg(0) & 0xFF)}, imports=VIDEO_IMPORTS),
    case(f"?SetupMultisampling{DEV}AEAAXKK{MODE}", "void", numbers(multisampling, 100)),
    case(f"?ReInitialize{DEV}UEAAXKKK{MODE}", "void", numbers(again, 16),
         fakes={EXCLUSIVE: lambda r: 0, MULTI: lambda r: 0}, observe={MULTI: 2}, imports=VIDEO_IMPORTS),
]


# --- Flip
OA, POOL = {"oaIsRunning": lambda r: 0}, "?ResetPool@CConstantBufferPool@@QEAAXXZ"
FLIP_FAKES = {**ALLOWED, **LOCKS, POOL: lambda r: 0, "oaIsRunning": lambda r: r.m.u64(r.m.vas_running) & 1,
              "oaDisplayFrame": lambda r: log(r, "oaDisplayFrame", r.f64(0)), "atexit": lambda r: 0,
              ROOM: lambda r: 0}


def deque(r, at, items, offset, capacity=8):
    """A std::deque of elements with a block each, starting anywhere in its map."""
    blocks = [0] * capacity
    for i, item in enumerate(items):
        blocks[(offset + i) % capacity] = r.w.alloc(item)
    r.put(at + 8, struct.pack("<QQQQ", r.w.alloc(struct.pack(f"<{capacity}Q", *blocks)), capacity, offset, len(items)))


CAPTURE, IS_CAPTURING = "?CopyBuffer@CFrameRecorder@@UEAAXV?$CSmartPtr@VCSurface@Device3D@@@@AEBV?$ndStringBase@D@@_NW4" \
    "ECaptureMode@CFrameRecorderBase@@@Z", "?IsCapturing@CFrameRecorder@@UEAA_NXZ"


def capture(r):
    """The frame's surface and name; it drops the reference it was given."""
    surface = r.m.u64(r.arg(1))
    log(r, "CopyBuffer", surface, r.m.cstr(r.m.u64(r.arg(2)) + 0x18), r.arg(3) & 0xFF, r.arg(4) & 0xFFFFFFFF)
    r.write(surface + 8, struct.pack("<I", struct.unpack("<I", r.read(surface + 8, 4))[0] - 1))


def flip(w, i):
    r = presenting(w, i)
    r.fill_cache()
    targets(r)
    frame = 1000
    w.u32(w.va(FRAMES), frame)
    w.u32(w.va(ACCESS), 2)
    r.put(0xCC, struct.pack("<I", i % 4))
    chains(r, chain(r), chain(r, made=i % 11 != 10, result=RESULTS[i % 5] if i % 2 else 0))
    pick_age = lambda: frame + r.rng.choice((-3, 0, 1, 2))  # noqa: E731
    deque(r, 0x1F8, [struct.pack("<Q", r.texture(count=2)) + bytes(44) + struct.pack("<I", pick_age())
                     for _ in range(i % 5)], r.rng.randrange(8))
    deque(r, 0x230, [struct.pack("<Q", new_object(w.m, "ID3D11Texture2D")) + bytes(44) + struct.pack("<I", pick_age())
                     for _ in range(i // 2 % 4)], r.rng.randrange(8))
    w.m.vas_running = w.alloc(struct.pack("<Q", i % 3 == 0))
    recorder = w.alloc(struct.pack("<QQ", w.va("??_7CFrameRecorder@@6B@"), 0))
    w.u64(w.va(RECORDER), recorder)
    w.u32(w.va("gfx_D3D11DumpLiveObjects"), i % 4)
    w.m.vas_capturing = w.alloc(struct.pack("<Q", i % 4 == 1))
    return [r.device, w.alloc(struct.pack("<3I", 1, i % 3, 10))]


FLIP_FAKES |= {IS_CAPTURING: lambda r: r.m.u64(r.m.vas_capturing), CAPTURE: capture}
CASES.append(case(f"?Flip{DEV}UEAAXAEBUSFlipParams@2@@Z", "void", numbers(flip, 60), fakes=FLIP_FAKES,
                  observe={POOL: 1, ROOM: 1, "atexit": 0}))


# --- making and destroying the device
def make_device(w, i):
    return [1920, 1080, w.alloc(0x40), 60, 2, 1]


CTOR, DTOR = "??0CRenderDeviceD3D11@Device3D@@AEAA@XZ", "??1CRenderDeviceD3D11@Device3D@@AEAA@XZ"
INITIALIZE = f"?Initialize{DEV}UEAAXKKAEBVCPlatformContext@@KW4Enum@MultiSampleType@2@I@Z"


def construct(r):
    r.write(r.arg(0), struct.pack("<Q", VTABLE))
    return r.arg(0)


def initialized(r):
    log(r, "Initialize", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2) & 0xFFFFFFFF, r.arg(3),
        *(r.arg(i) & 0xFFFFFFFF for i in (4, 5, 6)))


RELEASE = f"?Release{DEV}UEAAXXZ"
ADAPTERS = [(0x10DE, 0x1200), (0x10DE, 0x1251), (0x10DE, 0x1088), (0x10DE, 0x1080), (0x1002, 0x1200), (0x8086, 0x412),
            (0x10DE, 0x1202), (0x10DE, 0x1201)]
FEATURES = "?UpdateDxFutureLevel@CSystemDetectionHelper@@SAXKK@Z"
LIMITS = "?UpdateLimitsQuality@CRenderConfig@@QEAAXAEBV?$ndStringBase@D@@@Z"
FETCH = "?FetchCaps@CRenderCaps@@UEAAXAEBVCPlatformContext@@@Z"
SLI = f"?DetectSLI@CRenderDevice{NS}IEAAXPEAUIUnknown@@@Z"
ATI = "?AtiQueryMgpuCount@@YAHXZ"
SWAP = f"?GetSwapChain{DEV}UEAAIPEAX@Z"


def create_factory(r):
    log(r, "CreateDXGIFactory", r.read(r.arg(0), 16))
    r.write(r.arg(1), struct.pack("<Q", new_object(r.m, "IDXGIFactory", output=r.m.d3d_adapter)))
    return 0


def create_device(r):
    """D3D11CreateDevice: all ten arguments; the feature level is the input's."""
    levels = struct.unpack("<3I", r.read(r.arg(4), 12))
    log(r, "D3D11CreateDevice", r.arg(0), r.arg(1) & 0xFFFFFFFF, r.arg(2), r.arg(3) & 0xFFFFFFFF, levels,
        *(r.arg(i) & 0xFFFFFFFF for i in (5, 6)), r.arg(7))
    r.write(r.arg(7), struct.pack("<Q", new_object(r.m, "ID3D11Device", desc=[r.m.d3d_level & 1, r.m.d3d_level >> 1 & 1])))
    r.write(r.arg(8), struct.pack("<I", (0xB000, 0xA100, 0xA000, 0xB100)[r.m.d3d_level % 4]))
    r.write(r.arg(9), struct.pack("<Q", new_object(r.m, "ID3D11DeviceContext")))
    return 0


def first(w, i):
    """A device fresh from its constructor, and the context it is given."""
    r = presenting(w)
    r.put(0xA0, bytes(0x18))
    r.put(0x1F0, struct.pack("<II", 7, 7))
    r.put(0xCC, struct.pack("<I", i % 3))
    if i % 2:
        s = r.surface(r.texture(count=2), count=3)
        r.put(0x188, struct.pack("<Q", s))
        r.put(0x1B0, struct.pack("<Q", s))
    vendor, device = ADAPTERS[i % 8]
    desc = [0] * 64 + [vendor, device, 0, 0, 0x12340000, i]
    w.m.d3d_adapter = new_object(w.m, "IDXGIAdapter")
    w.m.d3d_adapter_desc = w.alloc(struct.pack("<70I", *desc))
    w.m.d3d_level, w.m.vas_displays = i // 3, w.alloc(bytes(32))
    context = platform(w, i // 2)
    w.u64(context + 8, window(w))
    w.u8(context + 0x14, i % 5 < 2)
    w.u32(context + 0x38, (0, 1, 2, 0)[i % 4])
    if i % 7 == 3:
        w.u64(context + 0x20, 0)
    return [r.device, 1280, 720, context, 60, i % 6, i % 4]


START = {"CreateDXGIFactory": create_factory, "D3D11CreateDevice": create_device,
         "NvAPI_Initialize": lambda r: log(r, "NvAPI_Initialize") and r.m.d3d_level % 3,
         "?Initialize@CADLManager@@SAXXZ": lambda r: 0, SLI: lambda r: 0, MULTI: lambda r: 0, EXCLUSIVE: lambda r: 0,
         FETCH: lambda r: 0, SWAP: lambda r: 0, ATI: lambda r: (0, 1, 2, 4)[r.m.d3d_level % 4],
         FEATURES: lambda r: log(r, "UpdateDxFutureLevel", r.arg(0) & 0xFFFFFFFF, r.arg(1) & 0xFFFFFFFF),
         LIMITS: lambda r: log(r, "UpdateLimitsQuality", r.arg(0), r.m.cstr(r.m.u64(r.arg(1)) + 0x18))}
CASES.append(case(INITIALIZE, "void", numbers(first, 96), fakes=START, imports=VIDEO_IMPORTS,
                  observe={"?Initialize@CADLManager@@SAXXZ": 0, SLI: 2, MULTI: 2, FETCH: 2, SWAP: 2, ATI: 0}))
CASES += [
    case("?CreateAndInitialize@Device3D@@YAXKKAEBVCPlatformContext@@KW4Enum@MultiSampleType@1@I@Z", "void",
         numbers(make_device, 1), fakes={CTOR: construct, INITIALIZE: initialized}, observe={CTOR: 1}),
    case("?DestroyDevice@Device3D@@YAXXZ", "void", [lambda w: Rig(w) and []],
         fakes={RELEASE: lambda r: 0, DTOR: lambda r: 0}, observe={RELEASE: 1, DTOR: 1}),
]
DATA = [{"name": "nativeSurfaceFormat", "size": 256, "va": 0x1825ED3E0}, {"name": "primitiveTypeConverter", "size": 40}]
