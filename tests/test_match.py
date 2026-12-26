"""Blind matching and scoring on small invented symbol tables and PowerPC functions."""
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from match import match, validate  # noqa: E402
from tables import read_tsv, write_tsv  # noqa: E402


class Matching(unittest.TestCase):
    def build(self, functions, machine=0x1F2):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base = root / "analysis" / "sample"
            write_tsv(base / "functions.tsv", ("va", "name", "size", "bytes_sha256", "source", "thunk_of"), functions)
            write_tsv(base / "xenon_helpers.tsv", ("va", "name"), [("82000030", "__restgprlr_14")])
            with patch.object(match, "ROOT", root), patch.object(match.Build, "_scan"):
                b = match.Build("sample", None, blind=True)
                b.machine = machine
                return b

    def test_blind_uses_helper_inventory_without_symbol_names(self):
        b = self.build([("82000000", "__savegprlr_14", 32, "abc", "file.cpp", ""),
                        ("82000030", "unhelpful", 32, "abc", "", "")])
        self.assertEqual(set(b.fn), {0x82000000})
        self.assertEqual(b.fn[0x82000000]["name"], "")
        self.assertEqual(b.fn[0x82000000]["source"], "")

    def test_fingerprint_requires_same_machine_unique_and_long_enough(self):
        rows = [("82000000", "a", 24, "abc", "", ""), ("82000040", "b", 16, "small", "", ""),
                ("82000060", "c", 48, "", "", ""), ("82000090", "d", 24, "xyz", "", "82000000")]
        a = self.build(rows)
        b = self.build([("83000000", "different", 24, "abc", "", "")] + rows[1:])
        self.assertEqual(list(match.matching_bodies(a, b)), [(0x83000000, 0x82000000, (24, "abc"))])
        multiple = self.build(rows + [("820000C0", "e", 24, "abc", "", "")])
        for ref, tgt in ((a, multiple), (multiple, a), (a, self.build(rows, machine=0x8664))):
            self.assertEqual(list(match.matching_bodies(ref, tgt)), [])

    def scan(self, *ops):
        words = [(op << 26) | (rd << 21) | (ra << 16) | imm for op, rd, ra, imm in ops]
        data = struct.pack(f">{len(words)}I", *words)
        section = SimpleNamespace(VirtualAddress=0, Misc_VirtualSize=len(data), PointerToRawData=0,
                                  Characteristics=0x20000000)
        pe = SimpleNamespace(sections=[section], __data__=data)
        b = self.build([("82000000", "f", len(data), "abc", "", "")])
        with patch.object(b, "_note_constant") as constants:
            b._scan_ppc(pe, 0x82000000, 0x10000, {})
        return [call.args[1] for call in constants.call_args_list]

    def test_ori_reads_source_register_and_addi_sign_extends(self):
        self.assertEqual(self.scan((15, 6, 0, 0x1234), (15, 3, 0, 0xABCD),
                                   (24, 6, 3, 0xFEDC), (14, 4, 6, 0xFFFF)), [0x1234FEDC, 0x1233FFFF])

    def test_register_zero_and_clobbered_registers(self):
        self.assertEqual(self.scan((15, 0, 0, 0x1234), (14, 9, 0, 3), (24, 0, 7, 1)), [0x12340001])
        self.assertEqual(self.scan((15, 29, 0, 0x1234), (46, 28, 1, 8), (24, 29, 29, 0x8888)), [])


class Validation(unittest.TestCase):
    def setUp(self):
        self.ref = {"a": {"A", "alias"}, "b": {"B"}}
        self.target = {"1": {"alias"}, "2": {"C"}}
        self.rows = [dict(target_va=t, ref_va=r, ref_build="ref", method="body") for t, r in zip("123", "abc")]

    def test_folded_and_unverifiable(self):
        self.assertEqual(validate.score(self.rows, "ref", self.ref, self.target), {"body": [1, 1, 1]})

    def test_report_keeps_each_verdict_and_the_shared_alias(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "report.tsv"
            validate.score(self.rows, "ref", self.ref, self.target, report=path, target_id="target", criterion="symbol")
            data = list(read_tsv(path))
            self.assertEqual([r["verdict"] for r in data], ["agree", "disagree", "unverifiable"])
            self.assertEqual([r["shared_name"] for r in data], ["alias", "", ""])
            self.assertEqual({r["criterion"] for r in data}, {"symbol"})
            with self.assertRaises(ValueError):
                validate.score(self.rows * 2, "ref", self.ref, self.target, report=path)
            self.assertEqual(list(read_tsv(path)), data)

    def test_overload_fails_exact_symbol_check(self):
        with tempfile.TemporaryDirectory() as root, patch.object(validate, "ROOT", Path(root)):
            for bid, va, sym in (("ref", "a", "?f@@YAXH@Z"), ("target", "1", "?f@@YAXM@Z")):
                write_tsv(Path(root) / "analysis" / bid / "pdb" / "functions.tsv",
                          ("va", "symbol", "name"), [(va, sym, "f")])
            for strict, result in ((True, [0, 1, 0]), (False, [1, 0, 0])):
                tally = validate.score(self.rows[:1], "ref", validate.names("ref", strict), validate.names("target", strict))
                self.assertEqual(tally["body"], result)

    def test_invalid_or_empty_result_tables(self):
        for bad in ([], self.rows + [self.rows[0]], [dict(self.rows[0], ref_build="other")],
                    self.rows + [dict(self.rows[0], ref_va="new")], self.rows + [dict(self.rows[0], target_va="new")]):
            with self.assertRaises(ValueError):
                validate.score(bad, "ref", self.ref, self.target)


if __name__ == "__main__":
    unittest.main()
