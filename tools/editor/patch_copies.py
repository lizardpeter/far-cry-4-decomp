#!/usr/bin/env python3
"""Patch copies of the PC prototype's map editor files so it runs on the shipped, compiled data (docs/editor.md).

    python3 tools/editor/patch_copies.py <originals bin dir> <output dir>

Needs pefile. The originals are checked by SHA-256 and never written to. None of this touches the game's own start-up.
"""
import hashlib
import sys
from pathlib import Path

import pefile

SHA256 = {
    "Core_r64.dll": "8f24370a5d0326b2db493ef1d9d23c61868bc3db3db107dc84068b72972a4263",
    "EditorCore_r64.dll": "f48caba0af835124d958a2c1be25792b2a00db21066dae131295676769133515",
    "Editor_r64.exe": "b7180ec741c5c938852aca34b06c3a4f46cc6ee57d0a280a621efd0c1807b4f8",
    "EngineServices_r64.dll": "5f39e1b98de61956e42e370b4484c4daf433fa71b5dd0bd86327b5ddc433e738",
    "Engine_r64.dll": "a7a7ac70f623312e471388414e431b71c3f2436a05be027268bd5ab5be05d000",
    "GamEx_Release_DLL_x64.dll": "6a83054acd97d4db1225d6e411ad1f7c872b315ff7fec3135fe87ce7007c83d6",
    "OnlineSession_r64.dll": "fffbfbbf9a7de1b0f6d43e61dbc207d9b3449a2d0f045b68df750d9f32e88c06",
}

# file, address relative to the image base, original bytes, new bytes, why
PATCHES = [
    ("Editor_r64.exe", 0x5FEC4F, "66c785690200000001",
     "66c785690200000101", "useBigFile=1: mount the shipped archives"),
    ("EngineServices_r64.dll", 0x3282FF, "0f9405da111400",
     "c605da11140001", "ms_binaryMode=1: compiled databases"),
    ("EngineServices_r64.dll", 0x41152, "cccccccccccccccccccccccccccccccc",
     "48833d26634300007501c3e9feb82300", "SynchLoad: nothing to wait for before CEngine::Initialize"),
    ("EngineServices_r64.dll", 0x56F5, "e966732700",
     "e958ba0300", "route SynchLoad through it"),
    ("Core_r64.dll", 0x965C, "602e22",
     "a87901", "FormatStringHelper::Format null guard"),
    ("Core_r64.dll", 0x21008, "cccccccccccccccccccccccccccccccccc",
     "4885d27507488d15dc102400e9a7b42000", "FormatStringHelper::Format null guard"),
    ("Core_r64.dll", 0x13DD9, "cccccccccccccccccccccccccccccccccccccccccccccc",
     "0f1041100f11055c4540000f57c00f114110e9e0530700", "CFileManager destructor: set the mounted archives aside"),
    ("Core_r64.dll", 0x133A9, "e9225e0700",
     "e92b0a0000", "CFileManager destructor: set the mounted archives aside (route)"),
    ("Core_r64.dll", 0x13E31, "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc",
     "534883ec20488bd9e812da0c000f1005fb4440000f1143100f57c00f1105ed444000488bc34883c4205bc3", "CFileManager constructor: take over archives set aside"),
    ("Core_r64.dll", 0x5178, "e9d3c60d00",
     "e9b4ec0000", "CFileManager constructor: take over archives set aside (route)"),
    ("GamEx_Release_DLL_x64.dll", 0x138672, "740d",
     "eb0d", "stack-usage painting: assumes the Windows stack layout"),
    ("Editor_r64.exe", 0x5FEC5F, "c6856d02000000",
     "c6856d02000001", "loadTemplates=1: use the compiled object templates"),
    ("EditorCore_r64.dll", 0x26B515, "ff15358b5301",
     "909090909090", "keep the engine template manager"),
    ("EditorCore_r64.dll", 0x26B527, "49893b",
     "498b3b", "keep the engine template manager"),
    ("OnlineSession_r64.dll", 0x13303F, "e8a0160800",
     "31c0909090", "no store client: add-on 1163 is not owned"),
    ("Engine_r64.dll", 0x9104C, "cccccccccccccccccccccccccc",
     "4885c9750331c0c3e9f7108100", "null guard 8a2150"),
    ("Engine_r64.dll", 0x2D6CD, "e97e4a8700",
     "e97a390600", "route 8a2150"),
    ("Editor_r64.exe", 0x392B49, "0f8586020000",
     "90e986020000", "new map: do not auto-create the light-probe baking object"),
]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    if src.resolve() == dst.resolve():
        sys.exit("write the copies to another directory")
    dst.mkdir(parents=True, exist_ok=True)
    for name, sha in SHA256.items():
        data = bytearray((src / name).read_bytes())
        if hashlib.sha256(data).hexdigest() != sha:
            sys.exit(f"{name}: not the prototype's original")
        pe = pefile.PE(data=bytes(data), fast_load=True)
        for f, rva, old, new, why in PATCHES:
            if f != name:
                continue
            old, new, at = bytes.fromhex(old), bytes.fromhex(new), pe.get_offset_from_rva(rva)
            if data[at:at + len(old)] != old:
                sys.exit(f"{name} {rva:X}: unexpected bytes")
            data[at:at + len(new)] = new
            print(f"{name} {rva:X}: {why}")
        (dst / name).write_bytes(data)


if __name__ == "__main__":
    main()
