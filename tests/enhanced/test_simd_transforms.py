"""P0151 and P0152. Compare the DLL's baseline paths with the game in the emulator.
tests/simd/run.py also exercises the AVX2 paths on real hardware.
"""
from test_core_math import CASES as STOCK


def compare(inputs):
    def check(call):
        for i, args in enumerate(inputs):
            expected = call(args, original=True), call.heap
            actual = call(args), call.heap
            assert actual == expected, f"return value or output bytes differ at input {i}"
    return check


PREFIXES = ("??X?$Matrix44_tpl", "??D?$Matrix44_tpl", "?TransformPoint@", "?TransformVector@",
            "?TransformPointHomogenous4@", "?InvTransformPoint@", "?InvTransformVector@",
            "?SetOrthogonalInverse@", "?SetFromQuaternion@", "??DndRigidTransform@", "?SetInverse@ndRigidTransform@")
CASES = [{"name": c["name"], "ret": c["ret"], "check": compare(c["inputs"])}
         for c in STOCK if c["name"].startswith(PREFIXES)]
