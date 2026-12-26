"""The reconstruction's private-to-public symbol mapping, without clang or an original executable."""
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from external import EXTERN, STATIC, Coff  # noqa: E402
from init_locals import PC_LOCALS, expose_locals  # noqa: E402


class LocalSymbols(unittest.TestCase):
    source = Path("src/test.cpp")

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.obj = Path(temp.name) / "obj" / "test.obj"
        self.obj.parent.mkdir()
        self.names = {"local": "mapped", "??__Fcb": "??__Fcb"}
        self.original = {"mapped": [{"flags": ""}], "??__Fcb": [{"flags": "fi"}]}
        self.mapping = patch.dict(PC_LOCALS, {self.source.as_posix(): self.names})
        self.mapping.start()
        self.addCleanup(self.mapping.stop)

    def write_obj(self, *symbols):
        # A COFF header, short symbol records and an empty string table.
        data = struct.pack("<HHIIIHH", 0x8664, 0, 0, 20, len(symbols), 0, 0)
        for name, kind in symbols:
            data += struct.pack("<8sIhHBB", name.encode(), 0, 1, 0, kind, 0)
        self.obj.write_bytes(data + struct.pack("<I", 4))

    def expose(self):
        return expose_locals("pc_proto", self.source, self.obj, self.original)

    def test_link_copy_is_repeatable_and_only_exposes_selected_symbols(self):
        self.write_obj(("local", STATIC), ("other", STATIC), ("??__Fcb", STATIC))
        prior = self.obj.read_bytes()
        linked = self.expose()
        self.assertNotEqual(linked, self.obj)
        actual = [(n, k) for _, n, _, k in Coff(linked).symbols()]
        self.assertEqual(actual, [("mapped", EXTERN), ("other", STATIC), ("??__Fcb", EXTERN)])
        first = linked.read_bytes()
        self.assertEqual(self.expose().read_bytes(), first)
        self.assertEqual(self.obj.read_bytes(), prior)

    def test_other_targets_and_sources_pass_through(self):
        self.assertEqual(expose_locals("pc_other", self.source, self.obj, {}), self.obj)
        self.assertEqual(expose_locals("pc_proto", Path("src/other.cpp"), self.obj, {}), self.obj)

    def test_bad_map_entries(self):
        self.write_obj(("local", STATIC), ("??__Fcb", STATIC))
        for rows in ([], [{"flags": ""}] * 2, [{"flags": "f"}]):
            self.original["mapped"] = rows
            with self.subTest(rows=rows), self.assertRaisesRegex(ValueError, "MAP"):
                self.expose()

    def test_bad_object_entries(self):
        local = ("local", STATIC)
        for entries in ([], [local, local], [("local", EXTERN)], [local, ("mapped", EXTERN)]):
            self.write_obj(("??__Fcb", STATIC), *entries)
            with self.subTest(entries=entries), self.assertRaises(ValueError):
                self.expose()

    def test_two_sources_for_one_symbol(self):
        self.names["other"] = "mapped"
        with self.assertRaisesRegex(ValueError, "multiple locals"):
            self.expose()
