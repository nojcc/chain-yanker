import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "scripts" / "translate.py"


class TranslateTest(unittest.TestCase):
    """What the script says and writes. tests/translate has a program that runs what it writes."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.write("symbols.txt", "gBoat = 0x00200000;\n")
        self.write("renames.h", "")

    def write(self, name, text):
        (self.folder / name).write_text(text, encoding="utf-8")

    def read(self, name):
        return (self.folder / name).read_text(encoding="utf-8")

    def run_script(self, mode, *options):
        return subprocess.run([sys.executable, str(SCRIPT), mode, *options, "--symbols", "symbols.txt", "--depfile", "out.d"],
                              cwd=self.folder, capture_output=True, text=True, check=False)

    def translate(self, text):
        self.write("a.c", text)
        done = self.run_script("code", "a.c", "out.c")
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        return self.read("out.c")

    def test_refuses(self):
        self.write("a.h", "/* 1 */\n/* 2 */\nextern long gLong;\n")
        for text, line, message in (
                ("int f(void) {\n    return 1L << 2;\n}", "a.c:2", "`1L` has 8 bytes only on the PS2"),
                ("\n\nunsigned long gNumber;", "a.c:3", "`long` has 8 bytes only on the PS2"),
                ('#include "a.h"\nint gLater;', "a.h:3", "`long` has 8 bytes only on the PS2"),
                ("extern int gNumber;\nint gBoat = 3;", "a.c:2", "gBoat, which the PS2 has at an address, with a value"),
                ("_Thread_local int gNumber;", "a.c:1", "a thread's own variable"),
                ("void g(int*);\nvoid f(int n) {\n    int all[2][n];\n    g(all[0]);\n}", "a.c:3", "all, an array whose length"),
                ("int f(void) {\n    void* a = &&end;\nend:\n    return a != 0;\n}", "a.c:2", "AddrLabelExpr"),
                ("void* memset(void*, int, unsigned);\nvoid f(int* a) {\n    memset(a, 0, 4);\n}", "a.c:3", "memset, unless"),
                ("int atoi(const char* a) { return *a; }", "a.c:1", "atoi, which would replace"),
                ("void f(void) {\n    double depth = 1;\n    depth++;\n}", "a.c:3", "++ with a double"),
                ("float f(long long n) {\n    return n;\n}", "a.c:2", "a number of 8 bytes that becomes a float"),
                ("double f(unsigned long long n) {\n    return (double)n;\n}", "a.c:2", "that becomes a float")):
            self.write("a.c", text + "\n")
            done = self.run_script("code", "a.c", "out.c")
            self.assertEqual(done.returncode, 1, text)
            self.assertIn(f"{line}: error: ", done.stderr)
            self.assertIn(message, done.stderr)
            self.assertFalse((self.folder / "out.c").exists())

    def test_the_compiler_names_the_original_lines(self):
        self.write("a.h", "int gFirst;\n\n\nint gSecond;\n")
        self.write("a.c", '#include "a.h"\nint f(void) {\n    return gThird;\n}\n')
        done = self.run_script("code", "a.c", "out.c")
        self.assertEqual(done.returncode, 1)
        self.assertRegex(done.stderr, r"^a\.c:3:12: error: ")

    def test_lines_keep_their_numbers(self):
        out = self.translate("struct Boat {\n    int length;\n    int\n        *log, *end;\n} *gFirst,\n    *gLast;\nint gHere;\n")
        lines = out.splitlines()
        first = lines.index('# 1 "a.c" 2')
        self.assertEqual(lines[first + 1], "struct Boat {")
        self.assertIn("u32 log; u32 end", lines[first + 3])
        self.assertEqual([line.strip() for line in lines[first + 5:first + 7]], ["}", ";"])

    def test_dependencies(self):
        self.write("a.h", "extern int gHere;\n")
        self.translate('#include "a.h"\n')
        self.assertEqual(self.read("out.d").replace("\\\n", " ").split(), ["out.c:", "a.c", "a.h"])

    def test_unnamed_types(self):
        """Two headers can have one at the same place."""
        self.write("a.h", "enum { SAIL };\nextern struct { int* log; } gFirst;\n")
        self.write("b.h", "enum { OAR };\nextern struct { int* log; } gLast;\n")
        self.write("c.h", '#include "a.h"\n#include "b.h"\n')
        self.assertEqual(self.run_script("view", "c.h", "view/all.h", "--renames", "renames.h", "--root", ".").returncode, 0)
        self.assertIn("enum unnamed_a_1_1 { SAIL };", self.read("view/a.h"))
        self.assertIn("enum unnamed_b_1_1 { OAR };", self.read("view/b.h"))
        self.assertIn("struct unnamed_b_2_8 &gLast", self.read("view/b.h"))

    def test_code_for_cpp(self):
        """The view of a header leaves out what only C++ sees, other than the linkage."""
        linkage = '#ifdef __cplusplus\nextern "C" {\n#endif\n'
        end = "#ifdef __cplusplus\n} /* the end */\n#endif\n"
        self.write("a.h", linkage + "extern int gBoat;\n" + end +
                   "#ifdef __cplusplus /* a class */\nstruct Sail {\n    int* log;\n};\n#endif\nextern int gLast;\n")
        self.write("renames.h", "")
        self.assertEqual(self.run_script("view", "a.h", "view/all.h", "--renames", "renames.h", "--root", ".").returncode, 0)
        view = self.read("view/a.h")
        self.assertIn(linkage, view)
        self.assertIn(end, view)
        self.assertNotIn("Sail", view)
        self.assertIn("gLast", view)

    def test_headers(self):
        """The headers that didn't change aren't written again, and the one that all of them include says if any did."""
        self.write("a.h", "struct Boat;\nstruct Boat* First(void);\nstruct Boat* Last(void);\n")
        self.write("b.h", '#include "a.h"\nextern int gBoat;\n')
        self.write("renames.h", "#define Last Host_Last\n")
        options = ["b.h", "view/all.h", "--renames", "renames.h", "--root", "."]
        self.assertEqual(self.run_script("view", *options).returncode, 0)
        first = self.read("view/all.h")
        self.assertIn("Ps2Host::Address<struct Boat> First(void);\nstruct Boat* Last(void);\n", self.read("view/a.h"))
        self.assertIn("inline int &gBoat = *reinterpret_cast<int *>(PS2HOST_MEMORY + 0x00200000);", self.read("view/b.h"))
        self.assertIn('#include "all.h"\n', self.read("view/a.h"))
        before = (self.folder / "view/a.h").stat().st_mtime_ns
        self.assertEqual(self.run_script("view", *options).returncode, 0)
        self.assertEqual(self.read("view/all.h"), first)
        self.write("b.h", '#include "a.h"\nextern int gBoat, gOther;\n')
        self.assertEqual(self.run_script("view", *options).returncode, 0)
        self.assertNotEqual(self.read("view/all.h"), first)
        self.assertEqual((self.folder / "view/a.h").stat().st_mtime_ns, before)


if __name__ == "__main__":
    unittest.main()
