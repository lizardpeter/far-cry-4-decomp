"""Check lazy heap comparison against eager normalization, including odd trailing lengths."""
import importlib.util
import random
import struct
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

RUNNER = Path(__file__).resolve().parent / "differential/run.py"
HEAP = 0x10000000
POINTER = 0x200008000
ORIGINAL = 0x180001000


def normalize(va, data):
    result = bytearray(data)
    for offset in range(-va % 8, len(data) - 7, 8):
        if struct.unpack_from("<Q", data, offset)[0] == POINTER:
            struct.pack_into("<Q", result, offset, ORIGINAL)
    return bytes(result)


def state(data):
    return None, {}, data, []


class HeapComparison(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        harness = SimpleNamespace(HEAP=HEAP, CallFailed=Exception, Machine=None, World=None)
        spec = importlib.util.spec_from_file_location("runner", RUNNER)
        cls.runner = importlib.util.module_from_spec(spec)
        with patch.dict(sys.modules, harness=harness), patch.object(sys, "path", sys.path[:]):
            spec.loader.exec_module(cls.runner)

    def test_skip_equal_regions_only(self):
        calls = []

        def logged(va, data):
            calls.append(va)
            return normalize(va, data)

        a = bytes(4096) + struct.pack("<Q", ORIGINAL) + bytes(3000)
        b = bytes(4096) + struct.pack("<Q", POINTER) + bytes(3000)
        self.assertIsNone(self.runner.difference(state(a), state(a), logged))
        self.assertEqual(calls, [])
        self.assertIsNone(self.runner.difference(state(a), state(b), logged))
        self.assertEqual(calls, [HEAP + 4096, HEAP + 4096])

    def test_eager_and_lazy_agree_on_first_changed_word(self):
        rng = random.Random(88)
        for length in (0, 1, 6, 7, 8, 9, 1023, 1024, 1025, 1032, 4095, 4096, 6000):
            for _ in range(32):
                a = bytearray(rng.randbytes(length))
                b = bytearray(a)
                if length >= 8:
                    offset = 8 * rng.randrange(length // 8)
                    struct.pack_into("<Q", a, offset, ORIGINAL)
                    struct.pack_into("<Q", b, offset, POINTER)
                if length and rng.randrange(2):
                    b[rng.randrange(length)] ^= 1
                if rng.randrange(2):
                    b.extend(bytes(rng.randrange(16)))
                if rng.randrange(3) == 0:
                    del a[max(0, length - rng.randrange(10)):]
                x, y = normalize(HEAP, a), normalize(HEAP, b)
                n = max(len(x), len(y))
                changes = [i for i, (v, w) in enumerate(zip(x.ljust(n, bytes(1)), y.ljust(n, bytes(1)))) if v != w]
                diff = self.runner.difference(state(bytes(a)), state(bytes(b)), normalize)
                if changes:
                    self.assertTrue(diff and diff.startswith(f"heap at {HEAP + (changes[0] & ~7):X}:"), diff)
                else:
                    self.assertIsNone(diff)

    def test_padding_cannot_complete_a_pointer(self):
        a = struct.pack("<Q", POINTER)[:6]
        b = struct.pack("<Q", ORIGINAL)
        self.assertIsNotNone(self.runner.difference(state(a), state(b), normalize))
        self.assertIsNone(self.runner.difference(state(b), state(b + bytes(15)), normalize))
