"""Exercise the differential runner's records modes without game files or an emulator."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from tables import parts, read_tsv, write_tsv  # noqa: E402

HEADER = ("build", "va", "status", "src", "note")
OTHER = ("x360_release", "82000000", "compiles", "src/other.cpp", "keep")
MATCH = ("pc_proto", "180000100", "matches", "src/a.cpp", "existing note")
COMPILES = ("pc_proto", "180000200", "compiles", "src/b.cpp", "")

# The two addresses return different results for inputs other than zero.
HARNESS = """
from types import SimpleNamespace
import tables

tables.PART = 1  # exercise split-table writes
HEAP, CallFailed, World = 0, Exception, None

class Machine:
    def __init__(self, *args):
        self.vas = {"a": [1]}
        self.recon = SimpleNamespace(exports={"a": 2})
        self.fakes = {}

    def use(self, *args): pass
    def reset(self): pass
    def call(self, addr, args, ret): return args[0] * addr
    def effects(self, *, raw_heap=False): return {}, b"", []
    def canon_bytes(self, addr, data): return data
    def read(self, addr, size): return bytes([addr]) * size
"""


class DifferentialRecords(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.runner = root / "tests/differential/run.py"
        self.runner.parent.mkdir(parents=True)
        shutil.copyfile(ROOT / "tests/differential/run.py", self.runner)
        (root / "tools").mkdir()
        shutil.copyfile(ROOT / "tools/tables.py", root / "tools/tables.py")
        self.runner.with_name("harness.py").write_text(HARNESS)
        self.case = self.runner.with_name("test_example.py")
        self.case.write_text('CASES = [{"name": "a", "ret": "u32", "inputs": [[0]]}]\n')
        self.defined = root / "build/pc_proto/defined.tsv"
        write_tsv(self.defined, ("name", "kind", "src", "va"),
                  [("a", "function", "src/a.cpp", MATCH[1]), ("b", "function", "src/b.cpp", COMPILES[1])])
        self.records = root / "records/functions.tsv"
        write_tsv(self.records, HEADER, [MATCH, OTHER])

    def invoke(self, *args, code=0):
        result = subprocess.run([sys.executable, "-B", self.runner, *args], capture_output=True, text=True)
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, code, output)
        self.assertNotIn("Traceback", output)
        return output

    def rows(self):
        return [tuple(r[k] for k in HEADER) for r in read_tsv(self.records)]

    def test_filters_are_only_for_local_runs(self):
        for option in ("-k", "--module"):
            self.invoke(option, "a")
            for mode in ("--records", "--check-records"):
                self.assertIn("full run", self.invoke(option, "a", mode, code=2))
        self.invoke("--records", "--check-records", code=2)
        self.assertEqual(self.rows(), [MATCH, OTHER])

    def test_failed_case_does_not_demote_match(self):
        self.case.write_text('CASES = [{"name": "a", "ret": "u32", "inputs": [[1]]}]\n')
        self.assertIn("FAIL  a", self.invoke("--records", code=1))
        self.assertEqual(self.rows(), [MATCH, OTHER])

    def test_failed_data_comparison_does_not_write(self):
        with self.case.open("a") as f:
            f.write('DATA = [{"name": "a", "size": 1}]\n')
        self.assertIn("contents differ", self.invoke("--records", code=1))
        self.assertEqual(self.rows(), [MATCH, OTHER])

    def test_incomplete_inputs_do_not_clear_records(self):
        self.defined.unlink()
        self.assertIn("defined.tsv", self.invoke("--records", code=1))
        self.case.unlink()
        self.assertIn("no differential cases", self.invoke("--records", code=1))
        self.assertEqual(self.rows(), [MATCH, OTHER])

    def test_rebuild_during_a_run_does_not_change_records(self):
        with self.case.open("a") as f:
            f.write("from pathlib import Path\n")
            f.write(f"Path({str(self.defined.with_name('recon.dll'))!r}).write_bytes(b'new build')\n")
        self.assertIn("build changed", self.invoke("--records", code=1))
        self.assertEqual(self.rows(), [MATCH, OTHER])

    def test_check_then_refresh_split_records(self):
        self.assertIn("records/functions.tsv", self.invoke("--check-records", code=1))
        self.assertEqual(self.rows(), [MATCH, OTHER])
        self.invoke("--records")
        self.assertEqual(len(parts(self.records)), 3)
        self.assertEqual(self.rows(), [MATCH, COMPILES, OTHER])
        self.invoke("--check-records")
        self.invoke("--records")
        self.assertEqual(self.rows(), [MATCH, COMPILES, OTHER])


if __name__ == "__main__":
    unittest.main()
