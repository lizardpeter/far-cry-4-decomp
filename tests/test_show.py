"""Folded function lookups against tiny published tables and code blocks."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from tables import write_tsv  # noqa: E402


class FoldedFunctions(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root / "tools/ghidra").mkdir(parents=True)
        for path in ("tools/show.py", "tools/tables.py", "tools/ghidra/publish.py"):
            shutil.copyfile(ROOT / path, root / path)
        self.show = root / "tools/show.py"
        pc, xbox = root / "analysis/pc_proto", root / "analysis/x360_release"
        write_tsv(pc / "functions.tsv", ("va", "name", "source", "line", "size"),
                  [("180000010", "?Read@A@@", "a.cpp", 1, 12), ("180000020", "?Read@B@@", "b.cpp", 4, 20)])
        write_tsv(pc / "match/symbols.tsv", ("va", "ref_va", "ref_name", "source", "line"),
                  [("180000010", "82000010", "A::Read", "a.cpp", 1),
                   ("180000010", "82000020", "B::Read", "b.cpp", 2),
                   ("180000010", "82000030", "B::Read", "b.cpp", 3),
                   ("180000020", "82000040", "B::Read", "b.cpp", 4)])
        write_tsv(xbox / "pdb/functions.tsv", ("va", "name", "source", "line", "size"),
                  [("82000020", "B::Read", "b.cpp", 2, 16), ("82000050", "B::Other", "b.cpp", 5, 8)])
        write_tsv(xbox / "pdb/params.tsv", ("va", "params"), [("82000020", "arg: int")])
        write_tsv(xbox / "functions.tsv", ("va", "source"), [("82000020", "c.cpp")])
        for folder in (pc / "pseudocode", xbox / "pseudocode", root / "build/disasm"):
            folder.mkdir(parents=True)
        (root / "build/disasm/done").touch()
        (root / "build/disasm/a.cpp.asm").write_text("; 180000010  shared assembly\n")
        (pc / "pseudocode/a.cpp.c").write_text("// 180000010  shared PC code\n")
        (xbox / "pseudocode/c.cpp.c").write_text("// 82000020  shared Xbox code\n")

    def invoke(self, *args):
        return subprocess.check_output([sys.executable, "-B", self.show, *args], text=True)

    def test_alias_and_overloads_share_one_body_per_address(self):
        output = self.invoke("fn", "B::Read", "--x360")
        self.assertEqual(output.count("=== 180000010"), 1)
        self.assertEqual(output.count("=== 180000020"), 1)
        self.assertIn("B::Read  b.cpp:2", output)
        self.assertIn("82000020  params: arg: int", output)
        self.assertIn("82000030", output)
        self.assertNotIn("82000010", output)
        for body in ("shared PC code", "shared assembly", "shared Xbox code"):
            self.assertIn(body, output)

    def test_address_uses_first_match(self):
        output = self.invoke("fn", "180000010")
        self.assertIn("A::Read  a.cpp:1", output)
        self.assertNotIn("B::Read", output)

    def test_sourceless_primary_keeps_the_published_group(self):
        root = self.show.parents[1]
        pc = root / "analysis/pc_proto"
        write_tsv(pc / "functions.tsv", ("va", "name", "source", "line", "size"),
                  [("180000010", "?Read@A@@", "", "", 12)])
        write_tsv(pc / "match/symbols.tsv", ("va", "ref_va", "ref_name", "source", "line"),
                  [("180000010", "82000010", "A::Read", "", ""),
                   ("180000010", "82000020", "B::Read", "b.cpp", 2)])
        write_tsv(pc / "map/publics.tsv", ("va", "flags", "lib", "obj"),
                  [("180000010", "f", "", "a.obj"), ("180000010", "f", "other", "b.obj")])
        group = root / "build/disasm/_unattributed/180000000.asm"
        group.parent.mkdir()
        group.write_text("; 180000010  unattributed assembly\n")
        self.assertIn("unattributed assembly", self.invoke("fn", "B::Read"))

    def test_file_includes_aliases_and_keeps_unmatched_functions(self):
        output = self.invoke("file", "b.cpp")
        self.assertIn("180000010  x360 82000020", output)
        self.assertIn("180000010  x360 82000030", output)
        self.assertEqual(output.count("(Xbox 360 only)"), 1)
        self.assertIn("(Xbox 360 only)  x360 82000050", output)


if __name__ == "__main__":
    unittest.main()
