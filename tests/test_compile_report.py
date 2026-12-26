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
    "wrong-layout.c": "typedef struct { void *p; int i; } S;\ntypedef char S_check[sizeof(S) == 12 ? 1 : -1];\n"
                      "int f(S *s) { return s->i; }\n",
    "casts.c": "int f(void *p) { return (int)p; }\nchar *g(int a) { return a; }\n",
    "undeclared.c": "int f(void) { return g(); }\n",
    "vu0.c": 'void f(void *p) { __asm__ __volatile__("lqc2 $vf4, 0(%0)" : : "r"(p)); }\n',
    "replaced.c": '#include "godhand/outer.h"\nvoid f(void *p) { VU0_LQC2(4, p, 0); }\n',
    "unreplaced.c": '#include "godhand/vu0.h"\nvoid f(void) { VU0_NEW_MACRO(4); }\n',
    "menu.c": "void menu(void) { syntax error }\n",
    "builtin.c": "void f(void *p) { __builtin_delete(p); }\n",
    "both.c": 'int f(void) { __asm__ __volatile__("vnop"); return h(__builtin_next_arg()); }\n',
    "class.cc": "class A { public: long f(long); };\nlong A::f(long a) { return a; }\n",
    "overloads.cc": "class A { public: int f(long); int f(long long); };\n",
}


class TransformTest(unittest.TestCase):
    def test_removes_sections_but_keeps_lines(self):
        text = '__attribute__((\n  section(".text.f")))\nint y;\n'
        self.assertEqual(cr.transform(text), "\n\nint y;\n")

    def test_long_has_64_bits(self):
        self.assertEqual(cr.transform("unsigned long a = 1UL + 0x2l; long long b; long double c;"),
                         "unsigned long long a = 1ULL + 0x2LL; long long b; long double c;")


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
            stem = name.rsplit(".", 1)[0]
            units.append({"name": f"src/{stem}", "functions": [
                {"name": stem, "size": "8", "fuzzy_match_percent": 100.0}]})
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

    def test_good_files(self):
        for name in ("good.c", "layout.c", "casts.c", "class.cc"):
            self.assertTrue(self.files[name]["compiled"], name)
            self.assertFalse(self.files[name]["undeclared_calls"], name)

    def test_undeclared_calls(self):
        self.assertTrue(self.files["undeclared.c"]["compiled"])
        self.assertEqual(self.files["undeclared.c"]["undeclared_calls"], 1)

    def test_causes(self):
        self.assertCauses("wrong-layout.c", "layout")
        self.assertCauses("vu0.c", "mips-vu0")
        self.assertCauses("builtin.c", "builtin")
        self.assertCauses("both.c", "mips-vu0", "builtin")
        self.assertCauses("overloads.cc", "long-overload")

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
        self.assertIn("| **Compiles** | 48 / 96 (50.00%) | 6 / 12 (50.00%) |", self.summary)
        self.assertIn("C++, which the port can't build yet | 8 / 96 (8.33%) |", self.summary)


if __name__ == "__main__":
    unittest.main()
