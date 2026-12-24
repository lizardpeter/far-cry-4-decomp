"""A viewport on its way through the renderer: what test_graphicsrenderer_view.py and tests/enhanced/test_late_latch.py
build. Addresses and offsets as in include/code/graphicsrenderer."""
import struct

import test_graphicstoolbox_camera as cameras
from test_graphicstoolbox_camera import control, f32, number, rng, vec, zoom

SCENE_CAMERAS, CONFIGS = 0x182C166B8, 0x182C18080  # CSceneCamera's copies; CSceneRendererConfig's container
DATA_HANDLE = 0x182C1A564  # CSceneViewportPrivateData::ms_privateDataHandle
PROVIDER = 0x700
MARKS = (0x20, 0x70, 0xC0, 0x110, 0x160, 0x1B0, 0x200, *range(0x250, 0x4F0, 0x20), 0x630, 0x650, 0x670, 0x6C0, 0x6E0)


def provider(w, fill=0):
    """A CViewportShaderParameterProvider; each parameter knows how far back the dirty flag at +9 is"""
    d = bytearray(cameras.randomised(PROVIDER) if fill else bytes(PROVIDER))
    struct.pack_into("<IIBB", d, 0, 3, 0, 0, 0)
    struct.pack_into("<Q", d, 0x10, 0)
    d[0x4F0:0x630] = bytes(0x140)  # textures: none
    for at in (*range(0x20, 0x4F0, 0x10), *range(0x630, PROVIDER, 0x10)):
        if fill:
            struct.pack_into("<4f", d, at, *(f32(rng.uniform(-9, 9)) for _ in range(4)))
    for at in MARKS:
        struct.pack_into("<Qh", d, at, 0, 9 - at)
    return w.alloc(bytes(d))


def scene_camera(front, up, position=(10.0, 20.0, 5.0), ortho=False, fov=1.3, near_fov=1.1, fractions=(0.0, 0.0, 0.0),
                 right=(1.0, 0.0, 0.0), angles=(0.0, 0.0, 0.0)):
    """The bytes of a CSceneCamera"""
    d = bytearray(0xB0)
    struct.pack_into("<I8f", d, 8, int(ortho), 0.1, 3000.0, fov, fov, near_fov, near_fov, fov, fov)
    struct.pack_into("<2f", d, 0x48, 40.0, 30.0)
    struct.pack_into("<3f3f3f3f3f3f", d, 0x54, *position, *fractions, *front, *up, *right, *angles)
    return bytes(d)


def container(w, va, nodes):
    """Points a container's list of copies, held at `va`, to `nodes`"""
    w.u64(va, w.alloc(struct.pack("<QI", w.alloc(struct.pack(f"<{len(nodes)}Q", *nodes)), len(nodes))))


def viewport(w, camera, handle=1, update=(1, 1), config=(1, 1), size=(1920, 1080), at=(0, 0), time=5.0, compression=(1e5, 1.0),
             fov_scale=0, cameras_before=None):
    """(CRenderView2dContext, CSceneViewportPrivateData, CSceneViewport)"""
    c = cameras.config(w, 0, fov_scale, 0)
    w.f32(c + 0x78, 0.05)
    w.write(c + 0xC8, struct.pack("<2I", *config))
    scene = bytearray(0x60)
    struct.pack_into("<f", scene, 0xC, time)
    struct.pack_into("<2f", scene, 0x1C, 0.5, 2.0)  # ambient occlusion's range
    struct.pack_into("<2f", scene, 0x34, *compression)
    container(w, CONFIGS + 0x18, [w.alloc(bytes(scene))])
    container(w, SCENE_CAMERAS, [0, camera, 0])
    data = w.alloc(bytes(0xD00))
    for i in range(3):
        w.write(data + 0x20 + 0x420 * i, cameras_before[i] if cameras_before else w.read(control(w), 0x420))
    w.f32(data + 0xC80, 0.5)
    w.u32(DATA_HANDLE, 2)
    v = w.alloc(struct.pack("<QQI", 0, w.alloc(struct.pack("<5Q", 0, 0, 0, data, 0)), 0x5000000 | handle) + bytes(0x60))
    w.write(v + 0x38, bytes(update))
    d = bytearray(0xB0)
    struct.pack_into("<4i", d, 0x18, *at, *size)
    struct.pack_into("<2f", d, 0x90, f32(0.0003), f32(-0.0007))
    struct.pack_into("<QQ", d, 0xA0, v, data)
    return w.alloc(bytes(d)), data, v


def singleton(r):  # CSceneObjectContainer::GetCopySingleton: the handle of the one there is
    r.write(r.arg(1), struct.pack("<I", 0x3000000))
    return r.arg(1)


def video_mode(r):
    va = r.alloc(0x28)
    r.write(va, struct.pack("<8xIIf", 1920, 1080, 16 / 9) + bytes(20))
    return va


# The 2nd is a template's instantiation that the linker folded with others.
FAKES = {"?GetVideoMode@CRenderDevice@Device3D@@QEBAAEBUSVideoMode@2@XZ": video_mode, 0x1801C3BB0: singleton}
