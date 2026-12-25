import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import compile_report as cr  # noqa: E402

HEADER = """\
typedef struct Node { struct Node *next; int value; } Node;
typedef char Node_check[((int)&((Node *)0)->value == 4) ? 1 : -1];
"""
VU0_HEADER = """\
#define VU0_LQC2(reg, base, off) __asm__ __volatile__("lqc2 $vf" #reg ", %1(%0)" : : "r"(base), "i"(off))
#define VU0_NEW_MACRO(reg) __asm__ __volatile__("vnew $vf" #reg)
"""
SECTION = '__attribute__((section(".text.f")))\n'
SOURCES = {
    "good.c": SECTION + "int f(int a) { return a + 1; }\n",
    "layout.c": '#include "node.h"\n' + SECTION + "int f(Node *n) { return n->value; }\n",
    "hidden.c": "typedef struct { void *p; void *q; int i; } S;\nint f(S *s) { return s->i; }\n",
    "truncates.c": "int f(void *p) { return (int)p; }\n",
    "undeclared.c": "int f(void) { return g(); }\n",
    "vu0.c": 'void f(void *p) { __asm__ __volatile__("lqc2 $vf4, 0(%0)" : : "r"(p)); }\n',
    "replaced.c": '#include "godhand/outer.h"\nvoid f(void *p) { VU0_LQC2(4, p, 0); }\n',
    "unreplaced.c": '#include "godhand/vu0.h"\nvoid f(void) { VU0_NEW_MACRO(4); }\n',
    "menu.c": "void menu(void) { syntax error }\n",
    "builtin.c": "void f(void *p) { __builtin_delete(p); }\n",
    "padding.c": '#include "node.h"\nstruct S { Node n; char pad[0xC - sizeof(Node)]; };\nint f(struct S *s) { return s->pad[0]; }\n',
    "loose-padding.c": '#include "node.h"\nstruct S { Node n; char pad[0xC - 1 * sizeof(Node)]; };\nint f(struct S *s) { return s->pad[0]; }\n',
    "implicit.c": "char *f(int a) { return a; }\n",
    "both.c": 'char *f(int a) { __asm__ __volatile__("vnop"); return a; }\n',
}


class TransformTest(unittest.TestCase):
    def test_removes_sections_and_checks_but_keeps_lines(self):
        text = SECTION + "typedef char x\n  [sizeof(int) == 4 ? 1 : -1];\nint y;\n"
        out = cr.transform(text, "native")
        self.assertNotIn("section", out)
        self.assertNotIn("typedef", out)
        self.assertEqual(out.count("\n"), text.count("\n"))

    def test_padding_never_gets_smaller_than_a_byte(self):
        for size in ("0xC - sizeof(Node)", "0x20 - 8 - sizeof(struct Node) * COUNT"):
            self.assertEqual(cr.transform(f"char pad[{size}];", "native"),
                             f"char pad[(long long)({size}) > 0 ? ({size}) : 1];")
        for other in ("char a[0xC - 4];", "int x[(N - sizeof(T)) / 4];"):
            self.assertEqual(cr.transform(other, "native"), other)
        self.assertIn("[0xC - sizeof(Node)]", cr.transform("char pad[0xC - sizeof(Node)];", "checked"))

    def test_checked_variant_keeps_checks(self):
        self.assertIn("Node_check", cr.transform(HEADER, "checked"))

    def test_ilp32_widens_long_once(self):
        self.assertEqual(cr.transform("unsigned long a; long long b; long double c;", "ilp32"),
                         "unsigned long long a; long long b; long double c;")


class MeasureTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        base = Path(cls.folder.name)
        for name in ("decomp/src", "decomp/include/godhand", "decomp/progress"):
            (base / name).mkdir(parents=True)
        (base / "decomp/include/node.h").write_text(HEADER)
        (base / "decomp/include/godhand/outer.h").write_text('#include "godhand/vu0.h"\n')
        (base / "decomp/include/godhand/vu0.h").write_text(VU0_HEADER)
        units = [{"name": "asm/raw", "functions": [{"name": "raw", "size": "8", "fuzzy_match_percent": 50.0}]}]
        for name, text in SOURCES.items():
            (base / "decomp/src" / name).write_text(text)
            units.append({"name": f"src/{name[:-2]}", "functions": [
                {"name": name[:-2], "size": "8", "fuzzy_match_percent": 100.0}]})
        views = {"name": ["menu", "good"], "addr": [cr.excluded_ranges()[0][0], cr.excluded_ranges()[0][1]]}
        (base / "decomp/progress/code_views.json").write_text(json.dumps(views))
        measures = {"matched_functions": len(SOURCES), "matched_code": str(8 * len(SOURCES))}
        (base / "decomp/progress/report.json").write_text(json.dumps({"units": units, "measures": measures}))
        subprocess.run([sys.executable, str(ROOT / "scripts/compile_report.py"), "--decomp", str(base / "decomp"),
                        "--build-dir", str(base / "out"), "--summary", str(base / "summary.md")],
                       check=True, capture_output=True, text=True)
        data = json.loads((base / "out/results.json").read_text())
        cls.files = {f["file"][4:]: f for f in data["files"]}
        cls.summary = (base / "summary.md").read_text()

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def assertCauses(self, name, *causes):
        self.assertFalse(self.files[name]["compiled"])
        self.assertEqual(set(self.files[name]["causes"]), set(causes))

    def test_good_file(self):
        good = self.files["good.c"]
        self.assertTrue(good["compiled"])
        self.assertFalse(good["failed_checks"] or good["changed_structs"] or good["truncates"])

    def test_failed_check_is_a_layout_problem_not_a_compile_failure(self):
        self.assertTrue(self.files["layout.c"]["compiled"])
        self.assertEqual(self.files["layout.c"]["failed_checks"], 1)
        self.assertEqual(self.files["layout.c"]["ilp32_check_failures"], 0)

    def test_outgrown_padding_is_a_layout_problem(self):
        self.assertTrue(self.files["padding.c"]["compiled"])
        self.assertTrue(self.files["padding.c"]["failed_checks"])
        self.assertTrue(self.files["padding.c"]["changed_structs"])

    def test_layout_change_without_a_check(self):
        self.assertTrue(self.files["hidden.c"]["compiled"])
        self.assertEqual(self.files["hidden.c"]["failed_checks"], 0)
        self.assertTrue(self.files["hidden.c"]["changed_structs"])

    def test_other_64_bit_problems(self):
        self.assertTrue(self.files["truncates.c"]["truncates"])
        self.assertTrue(self.files["undeclared.c"]["compiled"])
        self.assertTrue(self.files["undeclared.c"]["undeclared_calls"])

    def test_causes(self):
        self.assertCauses("vu0.c", "mips-vu0")
        self.assertCauses("builtin.c", "builtin")
        self.assertCauses("loose-padding.c", "pointer-padding")
        self.assertCauses("implicit.c", "pointer-cast")

    def test_assembly_error_hidden_behind_a_pointer_error(self):
        self.assertCauses("both.c", "mips-vu0", "pointer-cast")

    def test_replacement_header(self):
        self.assertTrue(self.files["replaced.c"]["compiled"])
        self.assertFalse(self.files["replaced.c"]["compiled_without_replacements"])
        self.assertTrue(self.files["good.c"]["compiled_without_replacements"])

    def test_macro_without_a_replacement_is_a_failure(self):
        self.assertCauses("unreplaced.c", "mips-vu0")
        self.assertIn("Macros without a replacement: `VU0_NEW_MACRO`.", self.summary)

    def test_excluded_functions_are_not_counted(self):
        self.assertNotIn("menu.c", self.files)
        self.assertIn("1 matched functions (8 bytes) of the sound test menu", self.summary)

    def test_summary(self):
        self.assertIn("| **Compiles** | 56 / 104 (53.85%) | 7 / 13 (53.85%) |", self.summary)


if __name__ == "__main__":
    unittest.main()
