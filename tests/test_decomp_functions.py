import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import decomp_functions as df  # noqa: E402


def mark(name):
    return f'__attribute__((section(".text.{name}")))'


SOURCE = f"""#include "a.h"
extern int g(int);
{mark("one")}
int one(char *s) {{
    if (*s == '{{') {{ /* }} */ return g("}}"[0]); }}
    return 1;
}}
int shared;
{mark("two")} void two(void); // only declared
{mark("two")}
void two(void) {{ }}
int last;
"""


class SelectTest(unittest.TestCase):
    def test_keeps_the_wanted_function(self):
        text = df.select(SOURCE, ["two"])
        self.assertNotIn("int one", text)
        self.assertIn("void two(void) { }", text)
        for kept in ('#include "a.h"', "extern int g(int);", "int shared;", "int last;"):
            self.assertIn(kept, text)

    def test_braces_in_text_and_comments_do_not_count(self):
        text = df.select(SOURCE, ["one"])
        self.assertIn("return 1;\n}\nint shared;", text)
        self.assertNotIn("void two", text)

    def test_lines_keep_their_numbers(self):
        text = df.select(SOURCE, ["two"])
        self.assertEqual(text.splitlines().index("int last;"), SOURCE.splitlines().index("int last;"))

    def test_missing_function(self):
        with self.assertRaisesRegex(ValueError, "three"):
            df.select(SOURCE, ["one", "three"])


class FixTest(unittest.TestCase):
    def test_fix(self):
        self.assertEqual(df.fix(["a = (int)p;"], [{"from": "(int)p", "to": "p"}]), ["a = p;"])

    def test_two_copies(self):
        self.assertEqual(df.fix(["a = (int)p;", "b"], [{"from": "(int)p", "to": "p"}]), ["a = p;", "b"])
        with self.assertRaises(ValueError):
            df.fix(["a", "b"], [{"from": "(int)p", "to": "p"}])

    def test_fix_applies_exactly_once(self):
        for text in ("a = p;", "(int)p (int)p"):
            with self.assertRaises(ValueError):
                df.fix([text], [{"from": "(int)p", "to": "p"}])


class NativeTest(unittest.TestCase):
    def test_padding_after_a_struct_that_may_have_grown(self):
        text = df.native("char pad48[0x50 - sizeof(cIDBaseObj)];\nchar pad4C[0x50 - 0x4C];\n")
        self.assertIn("(0x50 - sizeof(cIDBaseObj)) : 1]", text)
        self.assertIn("char pad4C[0x50 - 0x4C];", text)

    def test_long_is_64_bits(self):
        self.assertEqual(df.native("extern unsigned long a; long long b; long double c;"),
                         "extern unsigned long long a; long long b; long double c;")


class ListTest(unittest.TestCase):
    def test_list(self):
        self.assertEqual(df.read_list("# comment\n\na.c f g\nb/c.c h\n"), {"a.c": ["f", "g"], "b/c.c": ["h"]})


if __name__ == "__main__":
    unittest.main()
