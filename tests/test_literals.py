import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "differential"))
from literals import identifier_offset  # noqa: E402


class IdentifierLiterals(unittest.TestCase):
    def test_packed_after_binary_constant(self):
        for prefix in (b"\xff" * 8, b"\x00\x00\x80?\xcd\xcc\xcc="):
            data = prefix + b"EventType\0"
            self.assertEqual(identifier_offset(data, (0, len(data)), b"EventType"), 8)

    def test_reject_suffix_duplicate_and_misalignment(self):
        name = b"EventType\0"
        for data in (b"Another_" + name, b"prefix: " + name, b"\xff" * 7 + b"A" + name,
                     b"\xff" + name, name * 2, name[:-1], name[:-1] + b"s\0"):
            self.assertIsNone(identifier_offset(data, (0, len(data)), name[:-1]), data)

    def test_search_confined_to_section(self):
        data = b"EventType\0" + b"\xff" * 6 + b"EventType\0"
        self.assertEqual(identifier_offset(data, (16, len(data)), b"EventType"), 16)
        self.assertIsNone(identifier_offset(data, (16, len(data) - 1), b"EventType"))
        self.assertIsNone(identifier_offset(b"ID\0", (0, 3), b"ID"))
