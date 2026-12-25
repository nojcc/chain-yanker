import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import stand_ins as si  # noqa: E402

HEADER = """#include "bindings/stand_in.h"
PS2_BEGIN_DECLS
{}
PS2_END_DECLS
"""


def signature(text):
    return [d.signature for d in si.declarations(text)][0]


def run(header, source, decomp_headers=(), decomp_sources=(), names=("f",), symbols=None, pointers=(),
        built=(), corrections=None):
    needed = [{"group": "g", "address": f"0x{i:08X}", "name": n} for i, n in enumerate(names)]

    def collect(texts):
        found = {}
        for d in (d for text in texts for d in si.declarations(text)):
            found.setdefault(d.name, []).append(d.signature)
        return found

    return si.check(needed, symbols or {}, [HEADER.format(header)], [source],
                    collect(decomp_headers), collect(decomp_sources), pointers, built,
                    {n: signature(text) for n, text in (corrections or {}).items()})


def traced(value, kind="pointer", confidence="certain", name="f"):
    return {"name": name, "value": value, "kind": kind, "confidence": confidence, "evidence": "dereferenced"}


class SignatureTest(unittest.TestCase):
    def test_parameter_names_do_not_matter(self):
        self.assertEqual(signature("int f(short a, Thing *b, unsigned c);"),
                         signature("extern int f(short, struct Thing *, unsigned int x);"))

    def test_types_matter(self):
        base = signature("int f(int a, void *b);")
        for text in ("void f(int a, void *b);", "int f(short a, void *b);", "int f(int a, const void *b);",
                     "int f(int a);", "int f(int a, void **b);"):
            self.assertNotEqual(base, signature(text), text)

    def test_long_is_eight_bytes(self):
        self.assertEqual(signature("unsigned long f(long a);"), signature("unsigned long long f(long long a);"))

    def test_calls_are_not_declarations(self):
        self.assertEqual(list(si.declarations("void g(void) { return f(1); }"))[0].name, "g")
        self.assertEqual(len(list(si.declarations("void g(void) { return f(1); }"))), 1)

    def test_comments_and_attributes(self):
        text = '/* int no(void); */ __attribute__((section(".text.f")))\nint f(int a /* x */) {'
        self.assertEqual([d.name for d in si.declarations(text)], ["f"])


class CheckTest(unittest.TestCase):
    def test_confirmed(self):
        problems, _, rows = run("int f(int a);", "int f(int a) {", ["int f(int x);"])
        self.assertEqual(problems, [])
        self.assertEqual(rows[0]["confirmed"], "yes")

    def test_header_mismatch(self):
        problems, _, _ = run("int f(short a);", "int f(short a) {", ["int f(int x);"])
        self.assertEqual(len(problems), 1)

    def test_missing_and_duplicate(self):
        self.assertTrue(run("int f(void);", "", ["int f(void);"])[0])
        self.assertTrue(run("int f(void);", "int f(void) { } int f(void) {", ["int f(void);"])[0])
        self.assertTrue(run("", "", ["int f(void);"])[0])

    def test_stand_in_that_is_not_needed(self):
        problems, _, _ = run("int f(void);\nint g(void);", "int f(void) { } int g(void) {", ["int f(void);"])
        self.assertEqual(len(problems), 1)

    def test_unconfirmed_needs_the_marker(self):
        self.assertTrue(run("int f(int a);", "int f(int a) {", [], ["int f(int a) {"])[0])
        problems, _, rows = run("PS2_UNCONFIRMED int f(int a);", "int f(int a) {", [], ["int f(int a) {"])
        self.assertEqual(problems, [])
        self.assertEqual((rows[0]["confirmed"], rows[0]["declared_in"]), ("no", "source files"))

    def test_unconfirmed_pointer(self):
        ours = ("PS2_UNCONFIRMED int f(void *a);", "int f(void *a) {", [])
        self.assertTrue(run(*ours, ["int f(void *a) {"])[0])
        self.assertTrue(run(*ours, ["int f(int a) {"])[0])
        self.assertEqual(run(*ours, ["int f(int a) {"], pointers=[traced("1")])[0], [])
        self.assertTrue(run(*ours, ["int f(float a) {"], pointers=[traced("1")])[0])

    def test_unconfirmed_result(self):
        ours = ("PS2_UNCONFIRMED void* f(void);", "void* f(void) {", [], ["int f(void) {"])
        self.assertTrue(run(*ours)[0])
        self.assertEqual(run(*ours, pointers=[traced("result")])[0], [])

    def test_pointer_that_is_an_integer(self):
        ours = ("PS2_UNCONFIRMED int f(int a);", "int f(int a) {", [], ["int f(void *a) {"])
        self.assertTrue(run(*ours)[0])
        self.assertTrue(run(*ours, pointers=[traced("1")])[0])
        self.assertEqual(run(*ours, pointers=[traced("1", "integer")])[0], [])

    def test_wrong_pointer_rows(self):
        ours = ("PS2_UNCONFIRMED int f(void *a);", "int f(void *a) {", [], ["int f(void *a) {"])
        for extra in (traced("2"), traced("1", confidence="maybe"), traced("1", name="g")):
            self.assertEqual(len(run(*ours, pointers=[traced("1"), extra])[0]), 1, extra)

    def test_correction(self):
        ours = ("void* f(int a);", "void* f(int a) {", ["int f(int x);"])
        fix = {"f": "void* f(int a);"}
        self.assertTrue(run(*ours)[0])
        self.assertTrue(run(*ours, corrections=fix)[0])
        self.assertTrue(run(*ours, corrections=fix, pointers=[traced("result", confidence="likely")])[0])
        self.assertTrue(run(*ours, corrections=fix, pointers=[dict(traced("result"), evidence="")])[0])
        problems, notes, rows = run(*ours, corrections=fix, pointers=[traced("result")])
        self.assertEqual((problems, notes, rows[0]["confirmed"]), ([], [], "no"))
        self.assertEqual(rows[0]["declared_in"], "corrected header")

    def test_correction_and_stand_in_differ(self):
        self.assertTrue(run("int f(int a);", "int f(int a) {", ["int f(int x);"],
                            corrections={"f": "void* f(int a);"}, pointers=[traced("result")])[0])

    def test_correction_changes_only_what_is_proven(self):
        self.assertTrue(run("void* f(short a);", "void* f(short a) {", ["int f(int x);"],
                            corrections={"f": "void* f(short a);"}, pointers=[traced("result")])[0])

    def test_correction_of_a_function_without_a_stand_in(self):
        ours = ("int f(void);", "int f(void) {", ["int f(void);", "int g(int a);"])
        fix = {"g": "int g(void* a);"}
        self.assertEqual(run(*ours, corrections=fix, pointers=[traced("1", name="g")])[0], [])
        self.assertTrue(run(*ours, corrections=fix)[0])

    def test_correction_that_is_no_longer_needed(self):
        problems, notes, _ = run("void* f(void);", "void* f(void) {", ["void* f(void);"],
                                 corrections={"f": "void* f(void);"}, pointers=[traced("result")])
        self.assertEqual((problems, len(notes)), ([], 1))

    def test_built_from_the_decompilation(self):
        header, code = "int f(int a);", "int f(int a) { }"
        problems, _, rows = run(header, "", [header], built=[code])
        self.assertEqual((problems, rows[0]["code"]), ([], "decompilation"))
        self.assertTrue(run(header, code, [header], built=[code])[0])

    def test_unconfirmed_mismatch(self):
        self.assertTrue(run("PS2_UNCONFIRMED int f(int a);", "int f(int a) {", [], ["int f(float a) {"])[0])

    def test_changes_in_the_decompilation_are_notes(self):
        problems, notes, _ = run("PS2_UNCONFIRMED int f(int a);", "int f(int a) {", ["int newName(int a);"],
                                 symbols={"0x00000000": "newName"})
        self.assertEqual(problems, [])
        self.assertEqual(len(notes), 2)


class StructTest(unittest.TestCase):
    ORIGINAL = "typedef struct Job { int id; /* x */ char pad[4]; int owner; struct Job *next; } Job;"

    def check(self, text, pointers=()):
        return si.check_structs(si.structs(text), si.structs(self.ORIGINAL), pointers)

    def test_same(self):
        self.assertEqual(self.check(self.ORIGINAL), ([], set()))

    def test_proven_correction(self):
        corrected = self.ORIGINAL.replace("int owner", "void* owner")
        self.assertEqual(self.check(corrected, [traced("owner", name="Job")]), ([], {("Job", "owner")}))
        self.assertEqual(len(self.check(corrected)[0]), 1)
        self.assertEqual(len(self.check(corrected, [traced("owner", confidence="likely", name="Job")])[0]), 1)

    def test_array_of_another_struct(self):
        self.assertEqual(self.check("typedef struct Job { Old list[4]; } Job;")[0][0][:4], "Job:")
        original, ours = (si.structs("typedef struct Job { %s list[4]; } Job;" % name) for name in ("Old", "New"))
        self.assertEqual(si.check_structs(ours, original, [traced("list", name="Job") | {"kind": "struct"}]),
                         ([], {("Job", "list")}))
        self.assertEqual(len(si.check_structs(ours, original, [])[0]), 1)

    def test_header_without_functions(self):
        with tempfile.TemporaryDirectory() as folder:
            decomp, port = Path(folder) / "decomp", Path(folder) / "job.h"
            (decomp / "include").mkdir(parents=True)
            (decomp / "include" / "job.h").write_text(self.ORIGINAL)
            port.write_text(self.ORIGINAL.replace("int owner", "void* owner"))
            with mock.patch.object(si, "DECOMP", decomp), mock.patch.object(si, "port_headers", lambda: {"job.h": port}):
                self.assertEqual(len(si.find_corrections([])[1]), 1)
                self.assertEqual(si.find_corrections([traced("owner", name="Job")]), ({}, [], {("Job", "owner")}))

    def test_unknown_bytes(self):
        corrected = self.ORIGINAL.replace("char pad[4]", "Param pad")
        self.assertEqual(len(self.check(corrected)[0]), 1)
        self.assertEqual(self.check(corrected, [traced("pad", kind="struct", name="Job")]), ([], {("Job", "pad")}))

    def test_bytes_for_pointers(self):
        corrected = self.ORIGINAL.replace("char pad[4]", "_Alignas(8) char pad[2 * sizeof(void*)]")
        self.assertEqual(self.check(corrected), ([], set()))

    def test_pointer_that_is_an_address(self):
        corrected = self.ORIGINAL.replace("struct Job *next", "unsigned int next")
        self.assertEqual(len(self.check(corrected)[0]), 1)
        self.assertEqual(self.check(corrected, [traced("next", kind="PS2 address", name="Job")]),
                         ([], {("Job", "next")}))

    def test_other_changes(self):
        for changed in (self.ORIGINAL.replace("pad[4]", "pad[8]"), self.ORIGINAL.replace("int owner;", ""),
                        self.ORIGINAL.replace("Job;", "Work;").replace("struct Job {", "struct Work {")):
            self.assertEqual(len(self.check(changed)[0]), 1, changed)


if __name__ == "__main__":
    unittest.main()
