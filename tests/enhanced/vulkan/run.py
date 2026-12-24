#!/usr/bin/env python3
"""Tests of the Vulkan renderer (enhanced/vulkan) on this machine's Vulkan driver (docs/vulkan.md).

    python3 tests/enhanced/vulkan/run.py <data_win32> [test ...]

Draws with the game's own shaders, from the shadersobj archive of the PC prototype, and compares pixels; without the archive,
says so and succeeds. Needs clang++, a Vulkan 1.3 driver (Ubuntu: mesa-vulkan-drivers) and the Khronos validation layer
(vulkan-validationlayers), any message of which is a failure. The sources are those in the DLL; only the operating
system's side differs (platform_host.cpp).
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from corpus import HERE, ROOT, build, shader_paths, shaders

TESTS = {"triangle": ["x00000100.vso", "x000009a5.pso"], "otherlevel": ["x00000ea4.vso", "x0000326e.pso"], "swapchain": [],
         "pipelines": ["x00000100.vso", "x000009a5.pso"]}


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    data = Path(sys.argv[1])
    if not (data / "shadersobj.fat").exists():
        print(f"skipped: no shadersobj archive in {data}")
        return
    vulkan = ROOT / "enhanced" / "vulkan"
    exe = build("test_device", [*(p for p in sorted(vulkan.glob("*.cpp")) if p.name != "vk_platform_win32.cpp"),
                                HERE / "platform_host.cpp", HERE / "test_device.cpp"])
    layers = subprocess.run(["vulkaninfo", "--summary"], capture_output=True, text=True).stdout
    if "VK_LAYER_KHRONOS_validation" not in layers:
        sys.exit("the Khronos validation layer is not installed")
    archive = shaders.Archive(data / "shadersobj")
    paths = {p.rsplit("\\", 1)[1]: p for p in shader_paths(data)}
    failed = 0
    with tempfile.TemporaryDirectory() as folder:
        for test in sys.argv[2:] or TESTS:
            for name in TESTS[test]:
                (Path(folder) / name).write_bytes(archive.read(paths[name]))
            # with the check that work reading what other work wrote waits for it, which a software driver would not show
            env = {**os.environ, "VK_LAYER_VALIDATE_SYNC": "1", "FC4_VULKAN_FILES": folder}
            r = subprocess.run([exe, folder, test], capture_output=True, text=True, env=env)
            out = r.stdout + r.stderr
            print(out.rstrip())
            messages = [line for line in out.splitlines() if "VUID" in line or "SYNC-HAZARD" in line or "Validation" in line]
            if r.returncode or messages:
                failed += 1
                print(f"FAILED {test}: exit {r.returncode}, {len(messages)} validation messages")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
