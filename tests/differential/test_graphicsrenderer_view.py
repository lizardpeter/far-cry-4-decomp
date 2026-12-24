"""From the game's camera to the constant buffer: framerenderer/highlevelviewinfo.cpp, viewportshaderparameterprovider.inl,
helpers/camerahelper.cpp's view rays, the zoom of projectionmatrix.cpp, the fog of scenerendererframegraph.cpp,
shaderhandler/shaderparameterprovider.cpp and graphicsdatabase/base/sceneobjectmanager.cpp. No NaN goes in."""
import math
import struct

import latch_scene as ls
from spies import Vtables, spy
from test_graphicstoolbox_camera import CRT, axes, control, f32, fov, number, rng, vec, zoom

CRT = {**CRT, "expf": lambda r: ("f", f32(math.exp(r.f32(0))))}
CASES = []
BASE = "@?$CViewportShaderParameterProviderBase@VCViewportShaderParameterProvider@@VCShaderParameterIndirectTexture@@@@"
VEC, MATRIX = "AEBV?$ndVec_tpl@M$02@@", "AEBU?$Matrix44_tpl@M@@"


def case(name, ret, inputs, **more):
    CASES.append({"name": name, "ret": ret, "inputs": inputs, "imports": CRT, "fakes": ls.FAKES, "note": "finite inputs", **more})


def seeded(seed, build):
    def setup(w):
        rng.seed(seed)
        return build(w, seed)
    return setup


case("?GetHalfFovTanXY@@YAXMMAEAM0@Z", "void",
     [[("f", fov()), ("f", f32(rng.uniform(0.5, 4))), bytes(4), bytes(4)] for _ in range(60)])
POINTS = struct.Struct("<2i")
case("?MatrixScreenZoom@@YA?AU?$Matrix44_tpl@M@@AEBV?$ndVec_tpl@H$01@@00@Z", "ptr",
     [[bytes(64), POINTS.pack(*a), POINTS.pack(*b), POINTS.pack(1920, 1080)] for a in ((0, 0), (0, 3), (3, 0), (100, 50), (-20, -9))
      for b in ((1920, 1080), (1919, 1080), (1920, 1079), (700, 900))])




def filled(w):
    """A CControlCamera with a value of its own everywhere; nothing here needs the matrices to agree."""
    return w.alloc(b"".join(struct.pack("<f", number(4) or 1.0) for _ in range(0x420 // 4)))


def rays(w, seed):
    c = filled(w)
    w.write(c + 0x228, vec(fov()))
    w.write(c + 0x3C0, zoom())
    parameter = struct.pack("<Qh", 0, 9) + bytes(22)
    return [c, parameter, parameter, parameter]


PARAMETER = "AEAV?$CShaderParameter@V?$ndVec_tpl@M$02@@@@"
case(f"?ComputeCamVectorScalesAndOffset@CCameraHelper@@SAXAEBVCControlCamera@@{PARAMETER}11@Z", "void",
     [seeded(i, rays) for i in range(80)])


def set_camera(w, seed):
    c, culling = filled(w), filled(w)
    w.write(c + 0x220, vec(f32(rng.uniform(0.05, 2)), f32(rng.uniform(100, 4000)), fov(), fov()))
    w.write(c + 0x18, vec(f32(rng.uniform(0.7, 3))))
    matrix = lambda: vec(*(number(3) for _ in range(16)))
    return [ls.provider(w, 1), c, culling, vec(number(), number(), number()), vec(0.25, 0.5, 0.75), w.alloc(matrix()), w.alloc(matrix()),
            vec(f32(rng.uniform(-1e-3, 1e-3)), f32(rng.uniform(-1e-3, 1e-3)))]


case(f"?SetCameraParameters{BASE}QEAAXAEBVCControlCamera@@0{VEC}1{MATRIX}2AEBV?$ndVec_tpl@M$01@@@Z", "void",
     [seeded(i, set_camera) for i in range(80)])
case(f"?SetPreviousCamera{BASE}QEAAXAEBVCControlCamera@@@Z", "void",
     [seeded(i, lambda w, seed: [ls.provider(w, 1), filled(w)]) for i in range(40)])


def to_control(ortho):
    def build(w, seed):
        ls.cameras.config(w, 0, seed & 1, 0)
        _, front, up = axes()
        camera = ls.scene_camera(front, up, (number(), number(), number()), ortho, fov(), fov())
        return [control(w), camera, POINTS.pack(*rng.choice(((1920, 1080), (1280, 1024), (3440, 1440)))), w.alloc(zoom())]
    return build


case("?InitializeControlCameraV2@@YAXAEAVCControlCamera@@AEBVCSceneCamera@@AEBV?$ndVec_tpl@H$01@@AEBU?$Matrix44_tpl@M@@@Z", "void",
     [seeded(i, to_control(i % 3 == 0)) for i in range(60)])

STATIC = "@?L@??UpdateViewportPrivateData@@YAXAEBVCRenderView2dContext@@AEBV?$ndVec_tpl@H$01@@@Z@4"


def update_view(old=2.0, guard=1, **how):
    def build(w, seed):
        _, front, up = axes()
        w.f32(w.va(f"?m_oldGameTime{STATIC}MA"), old)
        w.u32(w.va(f"?$S9{STATIC}IA"), guard)
        camera = w.alloc(ls.scene_camera(front, up, (number(), number(), number()), seed % 5 == 0))
        view, data, _ = ls.viewport(w, camera, **how)
        return [view, POINTS.pack(1920, 1080)]
    return build


VIEWS = [update_view(), update_view(handle=0xFFFFFF), update_view(handle=3), update_view(handle=2), update_view(handle=700),
         update_view(guard=0), update_view(old=-1.0), update_view(old=0.0), update_view(old=5.0), update_view(old=9.0), update_view(guard=6, old=4.0),
         *(update_view(update=a, config=b) for a in ((0, 1), (1, 0), (1, 1)) for b in ((0, 1), (1, 0), (1, 1))),
         update_view(compression=(100.0, 4.0)), update_view(at=(100, 40), size=(800, 600)), update_view(fov_scale=1)]
UPDATE_VIEW = "?UpdateViewportPrivateData@@YAXAEBVCRenderView2dContext@@AEBV?$ndVec_tpl@H$01@@@Z"
case(UPDATE_VIEW, "void", [seeded(100 * s + i, v) for s in range(2) for i, v in enumerate(VIEWS)])


def near(ortho=0, same=False):
    def build(w, seed):
        ls.cameras.config(w, 0, 0, 0)
        w.f32(w.read(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), 8) and
              struct.unpack("<Q", w.read(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), 8))[0] + 0x78, 0.05)
        view = w.alloc(b"".join(w.read(filled(w), 0x420) for _ in range(3)) + bytes(0x60))
        w.u32(view + 0x420 + 0x20, ortho)
        a, b = fov(), fov()
        w.write(view + 0x420 + 0x18, vec(f32(16 / 9)))
        w.write(view + 0x420 + 0x220, vec(0.25, 3000.0, a, a if same else b))
        return [ls.provider(w, 1), ls.provider(w, 1), view, vec(f32(0.0004), f32(-0.0002))]
    return build


NEAR = "?FrameViewCloneViewportProviderForNearZ@@YAXAEAVCViewportShaderParameterProvider@@AEBV1@AEBVCRenderView3dContext@@AEBV?$ndVec_tpl@M$01@@@Z"
case(NEAR, "void", [seeded(i, near(i % 9 == 8, i % 9 == 7)) for i in range(45)])


def resize(w, seed):
    _, front, up = axes()
    camera = w.alloc(ls.scene_camera(front, up))
    view, data, _ = ls.viewport(w, camera, compression=(100.0, 4.0))
    info = w.alloc(bytes(0x1C60))
    w.write(info + 0x20, w.read(view, 0xB0))
    for at in (0xE40, 0x1540):
        w.write(info + at, w.read(ls.provider(w, 1), 0x700))
    if seed % 2:  # a frozen camera keeps its place, which may be another than the culling camera's
        w.u32(struct.unpack("<Q", w.read(w.va("?ms_instance@CRenderConfig@@1PEAV1@EA"), 8))[0] + 0xCC, 0)
    return [info, POINTS.pack(1280, 720)]


case("?UpdateViewportSize@CHighLevelViewInfo@@AEAAXAEBV?$ndVec_tpl@H$01@@@Z", "void", [seeded(i, resize) for i in range(8)])


def fog(w, seed):
    environment = w.alloc(vec(*(f32(rng.uniform(0.1, 3)) for _ in range(40)))) if seed % 4 else 0
    ls.ENVIRONMENT = environment
    c = filled(w)
    return [ls.provider(w, 1), c, *(vec(*(number(2) for _ in range(4))) for _ in range(3)), ("f", 0.0), seed & 1]


case("?SetupViewportFog@CSceneRendererFrameGraph@@SAXPEAVCViewportShaderParameterProvider@@AEBVCControlCamera@@AEBV?$ndVec_tpl@M$03@@22M_N@Z",
     "void", [seeded(i, fog) for i in range(40)],
     fakes={"?ReadCopy@CSceneEnvironment@@SAPEBV1@XZ": lambda r: ls.ENVIRONMENT})


def buffer(persistent, fixed, old, count=5):
    def build(w, seed):
        owner = bytearray(rng.randbytes(0x100))
        struct.pack_into("<IIBB", owner, 0, 2, 0, persistent, 1)
        struct.pack_into("<Q", owner, 0x10, w.alloc(bytes(0x20)) if old else 0)
        struct.pack_into("<H", owner, 0x20, 12)
        entries = b"".join(struct.pack("<IHHHHI", 0, 16 * i, 0x30 + 24 * i, 0x20 if i % 2 else 0xFFFF, 4 + 2 * i, 0) for i in range(count))
        registry = bytearray(0x8100)
        struct.pack_into("<QIIBBH", registry, 0x8020 + 2 * 0x18, w.alloc(entries), count, 0, 0, fixed, 0x90)
        w.u64(w.va("?ms_instance@CConstantBufferDefinitionRegistry@@1PEAV1@EA"), w.alloc(bytes(registry)))
        device = w.alloc(bytes(0x98) + struct.pack("<Q", 0x5FF700))
        ls.BUFFER, ls.MAPPED = w.alloc(bytes(0x20)), w.alloc(bytes(0x90))
        return [bytes(owner), struct.pack("<Q", device)]
    return build


POOL, CB = "@CConstantBufferPool@@QEAA", "@CConstantBuffer@@QEAA"
case("?UpdateConstantBuffer@IShaderParameterProvider@@IEBAXAEAVIDeviceObject@Device3D@@@Z", "void",
     [seeded(7, buffer(p, x, o, n)) for p in (0, 1) for x in (0, 1) for o in (0, 1) for n in (0, 5)],
     fakes={f"?Alloc{POOL}PEAVCConstantBuffer@@KK@Z": spy("Alloc", "puu", lambda r: ls.BUFFER),
            f"?Borrow{POOL}PEAVCConstantBuffer@@KK@Z": spy("Borrow", "puu", lambda r: ls.BUFFER),
            f"?Return{POOL}XPEAVCConstantBuffer@@K@Z": spy("Return", "ppu"),
            f"?Lock{CB}PEAXAEAVIDeviceObject@Device3D@@@Z": spy("Lock", "pp", lambda r: ls.MAPPED),
            f"?Unlock{CB}XAEAVIDeviceObject@Device3D@@@Z": spy("Unlock", "pp")})

KINDS = Vtables()
KIND = KINDS.table("type", {9: ("p", 0)})


def synchronize(count, index):
    def setup(w):
        table = w.alloc(KIND)
        types = [w.alloc(struct.pack("<QQ", table, i)) for i in range(count)]
        manager = bytearray(0x60)
        struct.pack_into("<QI", manager, 8, w.alloc(struct.pack(f"<{count}Q", *types) or bytes(8)), count)
        struct.pack_into("<I", manager, 0x48, index)
        return [bytes(manager)]
    return setup


case("?Synchronize@CSceneObjectManager@@QEAAXXZ", "void", [synchronize(n, i) for n in (0, 1, 3) for i in (0, 1, 2)], fakes=KINDS.fakes)
