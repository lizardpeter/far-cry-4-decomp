"""Check the dynamic type declarations against the independent PC MAP."""
import re
import sys
import unittest
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from tables import parts, read_tsv  # noqa: E402

MAP = ROOT / "analysis/pc_proto/map/publics.tsv"
SOURCE = ROOT / "src/code/core/basic/typehierarchies.cpp"


class TypeHierarchy(unittest.TestCase):
    def setUp(self):
        self.types = {}
        self.imported = set()
        for line in SOURCE.read_text().splitlines():
            if line.startswith("IMPORT_PARENT("):
                self.imported.add(line[14:-1])
            elif line.startswith(("TYPE_BRANCH(", "TYPE_CHILD(")):
                row = re.fullmatch(r"TYPE_(BRANCH|CHILD)\((\w+), (\w+), (\d+)\)  // ([0-9A-F]+) ([0-9A-F]+)", line)
                self.assertIsNotNone(row, line)
                kind, name, parent, level, static, member = row.groups()
                self.assertNotIn(name, self.types)
                self.types[name] = (kind, parent, int(level), static, member)
        self.assertTrue(self.types)

    def test_parent_order_and_depth(self):
        used, levels = set(), {}
        for name, (kind, parent, level, _, _) in self.types.items():
            if kind == "BRANCH":
                used.add(parent)
                self.assertNotIn(parent, self.types)
            else:
                self.assertIn(parent, levels)
                self.assertEqual(levels[parent] + 1, level)
            levels[name] = level
        self.assertEqual(used, self.imported)

    @unittest.skipUnless(parts(MAP), "PC MAP not checked out")
    def test_entry_points_and_local_statics(self):
        addresses = defaultdict(list)
        for row in read_tsv(MAP):
            if row["name"].startswith(("?GetClassHierarchyInfo@", "?GetHierarchyInfo@", "?sm_HierarchyInfo@")):
                addresses[row["name"]].append(row["va"])
        seen = set()
        for name, (_, parent, level, static, member) in self.types.items():
            with self.subTest(name=name):
                self.assertEqual(addresses[f"?GetHierarchyInfo@{name}@@UEBAPEBUSHierarchyInfo@CDynamicType@@XZ"], [member])
                self.assertEqual(addresses[f"?GetClassHierarchyInfo@{name}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ"], [static])
                for owner, depth in ((name, level), (parent, level - 1)):
                    symbol = (f"?sm_HierarchyInfo@?1??GetClassHierarchyInfo@{owner}@@SAPEBUSHierarchyInfo@CDynamicType@@XZ"
                              f"@4U?$SHierarchyInfoDecl@$0{depth - 1}@4@A")
                    self.assertEqual(len(addresses[symbol]), 1, symbol)
                for va in (static, member):
                    self.assertNotIn(va, seen)
                    seen.add(va)
