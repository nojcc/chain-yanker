import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import left_out as lo  # noqa: E402

START = """/* The file's own comment. */
#include "game/boats.h"

/* Defines an empty function. */
#define NOTHING(name, parameters) \\
    void name parameters { LEFT_OUT(name); }
#define ZERO(name, parameters) \\
    int name parameters { LEFT_OUT(name); return 0; }

"""


class LeftOutTest(unittest.TestCase):
    def read(self, text):
        return lo.read_groups(START + text)

    def test_groups(self):
        groups, problems = self.read("""/* Boats */
NOTHING(Boat_Row, (void* boat, int (*speed)(void))) /* rows it */
ZERO(Boat_Find,
     (struct Boat * boat, int number)) /* finds one, or
                                        * the last */

/* The harbour. The port has
 * another one. */
struct Bell* Harbour_FindBell(struct Harbour* harbour) { /* finds its bell */
    LEFT_OUT(Harbour_FindBell);
    return NULL;
}
""")
        self.assertEqual(problems, [])
        self.assertEqual(groups, [
            ("Boats", [("Boat_Row", "rows it"), ("Boat_Find", "finds one, or the last")]),
            ("The harbour. The port has another one.", [("Harbour_FindBell", "finds its bell")]),
        ])
        document = lo.make_document(groups)
        self.assertIn(" 3 functions ", document)
        self.assertIn("## Boats\n\n| Function | In the game |\n|---|---|\n| `Boat_Row` | Rows it |\n", document)
        self.assertIn("## The harbour\n\nThe port has another one.\n\n| Function", document)
        self.assertTrue(document.endswith("| `Harbour_FindBell` | Finds its bell |\n"))

    def test_missing_comments(self):
        _, problems = self.read("NOTHING(Boat_Row, (void)) /* rows it */\n")
        self.assertEqual(problems, ["Boat_Row: isn't in a group"])
        _, problems = self.read("/* Boats */\nNOTHING(Boat_Row, (void))\nNOTHING(Boat_Sink, (void)) /* sinks it */\n")
        self.assertEqual(problems, ["Boat_Row: no comment says what it does"])

    def test_functions_that_cannot_be_read(self):
        _, problems = self.read("/* Boats */\nvoid (*Boat_Row(void))(void) {\n    LEFT_OUT(Boat_Row);\n    return NULL;\n}\n")
        self.assertEqual(problems, ["1 functions are empty, but only 0 can be read"])
