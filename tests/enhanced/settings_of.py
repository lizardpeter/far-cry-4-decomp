"""The enhanced build's settings by name, wherever they are in enhanced/runtime/settings.h"""
import re
import struct
from pathlib import Path

FIELDS = re.findall(r"^\s*X\((\w+),\s*(\w+),", (Path(__file__).parents[2] / "enhanced/runtime/settings.h").read_text(), re.M)


def configure(w, **values):
    """configure(world, fov=90, vsync=1)"""
    base, names = w.m.recon.exports["?g_settings@@3UEnhancedSettings@@A"], [n for _, n in FIELDS]
    for name, value in values.items():
        i = names.index(name)
        w.write(base + 4 * i, struct.pack("<f" if FIELDS[i][0] == "float" else "<i", value))
