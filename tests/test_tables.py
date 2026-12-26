"""Regenerating the function ledger and multi-part analysis tables."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import tables  # noqa: E402


class TableWrites(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "rows.tsv"

    def values(self):
        return [r["name"] for r in tables.read_tsv(self.path)]

    def test_lazy_rewrite_and_transitions(self):
        tables.write_tsv(self.path, ["name"], [["one"], ["two"], ["three"]])
        with patch.object(tables, "PART", 12):
            tables.write_tsv(self.path, ["name"], ([s["name"].upper()] for s in tables.read_tsv(self.path)))
            self.assertEqual(len(tables.parts(self.path)), 3)
            self.assertEqual(self.values(), ["ONE", "TWO", "THREE"])
        tables.write_tsv(self.path, ["name"], ([s["name"]] for s in tables.read_tsv(self.path)))
        self.assertEqual(list(self.path.parent.iterdir()), [self.path])
        self.assertEqual(self.values(), ["ONE", "TWO", "THREE"])
        tables.write_tsv(self.path, ["name"], [])
        self.assertEqual(self.values(), [])

    def test_generator_error_preserves_old_table(self):
        def fail():
            yield ["one"]
            yield ["two"]
            raise RuntimeError("export failed")

        for limit in (12, 200):
            with patch.object(tables, "PART", limit):
                tables.write_tsv(self.path, ["name"], [["old1"], ["old2"]])
                before = sorted(self.path.parent.iterdir())
                with self.assertRaisesRegex(RuntimeError, "export failed"):
                    tables.write_tsv(self.path, ["name"], fail())
                self.assertEqual(self.values(), ["old1", "old2"])
                self.assertEqual(before, sorted(self.path.parent.iterdir()))

    def test_byte_limit_and_line_breaks(self):
        with patch.object(tables, "PART", 10):
            tables.write_tsv(self.path, ["name"], [["é"], ["é"]])
            self.assertEqual(len(tables.parts(self.path)), 2)
        tables.write_tsv(self.path, ["name"], [["one\rtwo\nthree\tfour"]])
        self.assertEqual(self.values(), ["one two three four"])
