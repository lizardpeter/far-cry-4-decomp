"""Stand-ins for Direct3D 11 and DXGI objects, for the device3d tests.

A fake object is a heap block: its vtable's address, a reference count, and what its methods answer with. The vtables'
entries are addresses that Machine.use hooks (FAKES), one for each method of each interface in
include/external/d3d11/d3d11.h, so the slot a call goes through decides which method it is. Every call is recorded with
its arguments: structures by their contents, arrays by their elements, objects by address.
"""
import re
import struct
from pathlib import Path

HEADER = Path(__file__).resolve().parents[2] / "include/external/d3d11/d3d11.h"
BASE = 0x702000  # free memory in the harness's thread block

# object fields after the vtable (+0) and the count (+8)
FAIL, CALLS, DESC, POINTER, OUTPUT, STATE, RESULT = 0x0C, 0x10, 0x18, 0x60, 0x68, 0x70, 0x74
SIZE = 0x80
E_FAIL = 0x80004005

DESC_SIZE = {"D3D11_BUFFER_DESC": 24, "D3D11_TEXTURE1D_DESC": 32, "D3D11_TEXTURE2D_DESC": 44,
             "D3D11_TEXTURE3D_DESC": 36, "DXGI_SWAP_CHAIN_DESC": 0x48}
DIMENSION = {"ID3D11Buffer": 1, "ID3D11Texture1D": 2, "ID3D11Texture2D": 3, "ID3D11Texture3D": 4}


def interfaces():
    """{interface: [(method, [(type, parameter)] or None when not declared)]} in vtable order, bases first."""
    out = {}
    text = re.sub(r"//.*", "", HEADER.read_text())
    for m in re.finditer(r"struct (?:__declspec\([^{]*?\)\) )?(\w+)(?: : (\w+))? \{(.*?)\n?\};", text, re.S):
        name, base, body = m.groups()
        if name != "IUnknown" and base not in out:
            continue
        methods = list(out.get(base, []))
        for v in re.finditer(r"virtual ([\w ]+?) (\w+)\((.*?)\) = 0;", body, re.S):
            params = []
            for p in filter(None, (x.strip() for x in v[3].replace("\n", " ").split(","))):
                t, n = re.fullmatch(r"(.*?)\s*(\w+)", re.sub(r"\s+", " ", p)).groups()
                params.append((t, n))
            methods.append((v[2], params))
        out[name] = methods
    return out


INTERFACES = interfaces()
NUMBER = {n: i for i, n in enumerate(INTERFACES)}


def address(interface, slot):
    return BASE + 8 * (NUMBER[interface] * 128 + slot)


def u32s(r, va, n):
    return struct.unpack(f"<{n}I", r.read(va, 4 * n))


def view_desc(kind):
    """A view's description: what its dimension gives a meaning to. The rest is whatever the stack held."""
    fields = {"SHADER_RESOURCE": {1: 2, 2: 2, 3: 4, 4: 2, 5: 4, 7: 2, 8: 2, 9: 2, 10: 4, 11: 3},
              "RENDER_TARGET": {2: 1, 3: 3, 4: 1, 5: 3, 7: 2, 8: 1},
              "DEPTH_STENCIL": {0: 1, 1: 2, 2: 4, 3: 2, 4: 4, 5: 1, 6: 3},  # its flags count as a field
              "UNORDERED_ACCESS": {1: 3, 2: 1, 3: 3, 4: 1, 5: 3, 8: 3}}[kind]

    def read(r, va):
        head = u32s(r, va, 2)
        return head + u32s(r, va + 8, fields.get(head[1], 0))
    return read


STRUCTS = {
    "D3D11_BUFFER_DESC": lambda r, va: u32s(r, va, 5), "D3D11_TEXTURE2D_DESC": lambda r, va: u32s(r, va, 11),
    "D3D11_TEXTURE3D_DESC": lambda r, va: u32s(r, va, 9), "D3D11_BOX": lambda r, va: u32s(r, va, 6),
    "RECT": lambda r, va: u32s(r, va, 4), "DXGI_MODE_DESC": lambda r, va: u32s(r, va, 7),
    "DXGI_SWAP_CHAIN_DESC": lambda r, va: u32s(r, va, 11) + (r.m.u64(va + 0x30),) + u32s(r, va + 0x38, 3),
    "D3D11_SUBRESOURCE_DATA": lambda r, va: r.m.u64(va), "GUID": lambda r, va: r.read(va, 16).hex(),
    "D3D11_QUERY_DESC": lambda r, va: u32s(r, va, 2), "D3D11_RASTERIZER_DESC": lambda r, va: u32s(r, va, 10),
    "D3D11_DEPTH_STENCIL_DESC": lambda r, va: (*u32s(r, va, 4), r.read(va + 16, 2), *u32s(r, va + 20, 8)),
    "D3D11_BLEND_DESC": lambda r, va: (*u32s(r, va, 2), *((*u32s(r, va + 8 + 32 * i, 7), r.read(va + 36 + 32 * i, 1))
                                                          for i in range(8))),
    "D3D11_VIEWPORT": lambda r, va: u32s(r, va, 30), "float": lambda r, va: u32s(r, va, 4),
    **{f"D3D11_{k}_VIEW_DESC": view_desc(k) for k in ("SHADER_RESOURCE", "RENDER_TARGET", "DEPTH_STENCIL",
                                                     "UNORDERED_ACCESS")}}


def decode(r, params):
    """The arguments as they are recorded: (values, {name: address of an output})."""
    values, outs, count = [], {}, None
    for i, (t, n) in enumerate(params, 1):
        raw = r.arg(i)
        plain = t.replace("const ", "").rstrip("*& ")
        if t == "float":
            values.append(struct.pack("<f", r.f32(i)))
        elif t.endswith("* const*"):
            values.append(tuple(r.m.u64(raw + 8 * k) for k in range(count)) if raw else None)
        elif t == "void*" and n == "data":  # CheckFeatureSupport's, which it fills
            outs[n] = raw
            values.append(raw != 0)
        elif plain == "D3D11_INPUT_ELEMENT_DESC":
            values.append(tuple((r.m.cstr(r.m.u64(at)), *u32s(r, at + 8, 6))
                                for at in range(raw, raw + 32 * (r.arg(i + 1) & 0xFFFFFFFF), 32)))
        elif t == "const unsigned int*":
            values.append(u32s(r, raw, count) if raw else None)
        elif t.startswith("const ") and plain in STRUCTS:
            values.append(STRUCTS[plain](r, raw) if raw else None)
        elif t.endswith("*") and (t.endswith("**") or plain in DESC_SIZE or plain in ("int", "unsigned int", "float")
                                  or plain.startswith(("D3D11_MAPPED", "D3D11_RESOURCE_DIMENSION", "DXGI_ADAPTER"))):
            if plain == "DXGI_SWAP_CHAIN_DESC" and params[0][0] == "IUnknown*":
                values.append(STRUCTS[plain](r, raw))  # CreateSwapChain's, which isn't const
            else:
                outs[n] = raw
                values.append(raw != 0)
        elif t.endswith("*") or t in ("HWND",):
            values.append(raw)
        elif t == "unsigned char":
            values.append(raw & 0xFF)
        else:
            values.append(raw & 0xFFFFFFFF)
        if n in ("count", "uavCount"):
            count = raw & 0xFFFFFFFF
            count = 0 if count > 128 else count
    return values, outs


def new_object(m, interface, **fields):
    """A new fake object. fields: desc (integers), pointer, output, state, result, fail (a bit for each creation)."""
    va = m.alloc(SIZE)
    m.write(va, struct.pack("<QI", vtable(m, interface), 1).ljust(SIZE, b"\0"))
    if desc := fields.get("desc"):
        m.write(va + DESC, struct.pack(f"<{len(desc)}I", *(d & 0xFFFFFFFF for d in desc)))
    for name, at, fmt in (("pointer", POINTER, "<Q"), ("output", OUTPUT, "<Q"), ("state", STATE, "<I"),
                          ("result", RESULT, "<I"), ("fail", FAIL, "<I")):
        if name in fields:
            m.write(va + at, struct.pack(fmt, fields[name]))
    return va


def vtable(m, interface):
    """The interface's vtable, at the same place for every object of a run: made with its first."""
    tables = m.__dict__.setdefault("com_vtables", {})
    entry = struct.pack("<Q", address(interface, 0))
    va = tables.get(interface)
    if va is None or m.top <= va or m.read(va, 8) != entry:  # the heap was reset since
        n = len(INTERFACES[interface])
        va = tables[interface] = m.alloc(8 * n)
        m.write(va, struct.pack(f"<{n}Q", *(address(interface, i) for i in range(n))))
    return va


def created(r, this, outs, interface, **fields):
    """A creation: fails when the bit of its number is set in the creator's `fail`."""
    fail, calls = u32s(r, this + FAIL, 2)
    r.write(this + CALLS, struct.pack("<I", calls + 1))
    out = next(iter(outs.values()))
    if fail >> calls & 1:
        return E_FAIL
    r.write(out, struct.pack("<Q", new_object(r.m, interface, **fields)))
    return 0


def behave(r, interface, method, this, values, outs):
    if method in ("AddRef", "Release"):
        n = u32s(r, this + 8, 1)[0] + (1 if method == "AddRef" else -1)
        r.write(this + 8, struct.pack("<I", n & 0xFFFFFFFF))
        return n & 0xFFFFFFFF
    if method == "GetType":
        r.write(outs["dimension"], struct.pack("<I", u32s(r, this + STATE, 1)[0] or DIMENSION[interface]))
    elif method == "EnumAdapters":
        r.write(outs["adapter"], r.read(this + OUTPUT, 8))
    elif interface == "IDXGIAdapter":  # GetDesc: the test keeps it, being too long for the object
        r.write(outs["desc"], r.read(r.m.d3d_adapter_desc, 0x118))
    elif method == "CreateDeferredContext":
        return created(r, this, outs, "ID3D11DeviceContext")
    elif method == "CheckFeatureSupport":
        r.write(outs["data"], r.read(this + DESC, values[2]))
    elif method == "GetDesc":
        size = 0x48 if interface == "IDXGISwapChain" else DESC_SIZE[INTERFACES[interface][-1][1][0][0].rstrip("*")]
        r.write(outs["desc"], r.read(this + DESC, size))
    elif method == "Map":
        pointer = r.m.u64(values[0] + POINTER)
        if not pointer:
            return E_FAIL
        r.write(outs["mapped"], struct.pack("<QII", pointer, 0x1230, 0x45600))
    elif method == "GetBuffer":
        texture = r.m.u64(this + POINTER)
        if not texture:
            return E_FAIL
        r.write(texture + 8, struct.pack("<I", u32s(r, texture + 8, 1)[0] + 1))
        r.write(outs["surface"], struct.pack("<Q", texture))
    elif method == "Present":
        return u32s(r, this + RESULT, 1)[0]
    elif method == "SetFullscreenState":
        r.write(this + STATE, struct.pack("<I", values[0]))
    elif method == "GetFullscreenState":
        if outs["fullscreen"]:
            r.write(outs["fullscreen"], r.read(this + STATE, 4))
        if outs["target"]:
            r.write(outs["target"], r.read(this + OUTPUT, 8))
        return u32s(r, this + RESULT, 1)[0]
    elif method == "GetContainingOutput":
        r.write(outs["output"], r.read(this + OUTPUT, 8))
    elif method == "CreateSwapChain":
        return created(r, this, outs, "IDXGISwapChain", pointer=r.m.u64(this + POINTER), output=r.m.u64(this + OUTPUT))
    elif method in ("CreateBuffer", "CreateTexture2D", "CreateTexture3D"):
        return created(r, this, outs, "ID3D11" + method[6:], desc=values[0], pointer=r.m.u64(this + POINTER))
    elif method in ("CreateBlendState", "CreateDepthStencilState", "CreateRasterizerState", "CreateInputLayout",
                    "CreateQuery"):
        return created(r, this, outs, "ID3D11" + method[6:])
    elif method == "GetData":  # the query's answers, one after another: the last stays
        query = values[0]
        calls = u32s(r, query + CALLS, 1)[0]
        r.write(query + CALLS, struct.pack("<I", calls + 1))
        result = u32s(r, query + DESC + 4 * min(calls, 7), 1)[0]
        if result < 0x80000000 and result != 1:
            r.write(outs["data"], r.read(query + POINTER, values[2]))
        return result
    elif method.startswith("Create") and method.endswith("View"):
        return created(r, this, outs, "ID3D11" + method[6:])
    elif method in ("CheckFormatSupport", "CheckMultisampleQualityLevels"):  # the answers, one after another
        calls = u32s(r, this + CALLS, 1)[0]
        r.write(this + CALLS, struct.pack("<I", calls + 1))
        r.write(next(iter(outs.values())), r.read(this + DESC + 4 * calls, 4))
        return u32s(r, this + RESULT, 1)[0]
    return 0


def fake(interface, method, params):
    name = f"{interface}::{method}"

    def fn(r):
        this = r.arg(0)
        values, outs = decode(r, params)
        r.m.calls.append((name, this, *values))
        return behave(r, interface, method, this, values, outs)
    return fn


FAKES = {address(i, k): fake(i, *m) for i in ("IDXGIOutput", "IDXGISwapChain", "IDXGIFactory", "IDXGIAdapter", "ID3D11Buffer",
                                              "ID3D11Texture1D", "ID3D11Texture2D", "ID3D11Texture3D", "ID3D11Device",
                                              "ID3D11DeviceContext", "ID3D11ShaderResourceView",
                                              "ID3D11RenderTargetView", "ID3D11DepthStencilView",
                                              "ID3D11UnorderedAccessView", "ID3D11BlendState", "ID3D11InputLayout",
                                              "ID3D11DepthStencilState", "ID3D11RasterizerState", "ID3D11Query")
         for k, m in enumerate(INTERFACES[i])}
