import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import waiting as wt  # noqa: E402

LIST = """# A comment

[Boats]
Boat_Row rows a boat
Boat_Stop stops it

[The harbour] also Boats
Harbour_Open opens it

[Replaced: drawing]
Boat_Draw draws a boat
"""
PROGRAM = r'''"Missing:"
"\n  Boat_Row"
"\n  Boat_Stop";'''
FUNCTIONS = {"Boat_Row": (1000, False), "Boat_Stop": (24, False), "Harbour_Open": (8, False),
             "Boat_Draw": (4, False), "Boat_Sink": (4, False), "Boat_Float": (4, True), "libRope": (4, False)}


class WaitingTest(unittest.TestCase):
    def find(self, text=LIST, program=PROGRAM, source="", handwritten=(), **changes):
        return wt.find_problems(wt.read_parts(text), {**FUNCTIONS, **changes}, program, {"boat.c": source}, {"libRope"},
                                handwritten)

    def test_parts(self):
        self.assertEqual(wt.read_parts(LIST), [
            ("Boats", [], [("Boat_Row", "rows a boat"), ("Boat_Stop", "stops it")]),
            ("The harbour", ["Boats"], [("Harbour_Open", "opens it")]),
            ("Replaced: drawing", [], [("Boat_Draw", "draws a boat")]),
        ])
        self.assertEqual(self.find(), [])

    def test_wrong_list(self):
        self.assertIn("no part called Ships", self.find(LIST.replace("also Boats", "also Ships"))[0])
        self.assertIn("no such function", self.find(LIST + "Boat_Fly flies\n")[0])
        self.assertIn("name the same", self.find(program=PROGRAM.replace("Boat_Stop", "Boat_Go"))[0])

    def test_matching_now(self):
        self.assertIn("Boat_Stop: the decompilation has matching C", self.find(Boat_Stop=(24, True))[0])
        self.assertEqual(self.find(Boat_Draw=(4, True)), [])  # the port keeps its own

    def test_own_code(self):
        code = "static int Helper(void) {\n    return 1;\n}\nvoid %s(int a,\n     int b) {\n    Boat_Row();\n}\n"
        for name in ("Boat_Draw", "Boat_Float", "libRope", "Boat_Other"):
            self.assertEqual(self.find(source=code % name), [])
        for name in ("Boat_Sink", "Boat_Row"):
            self.assertEqual(self.find(source=code % name),
                             [f"boat.c: has code for {name}, which the decompilation has no matching C for"])
        self.assertEqual(self.find(source="void Boat_Sink(void);\n"), [])
        self.assertEqual(self.find(source=code % "Boat_Sink", handwritten=["Boat_Sink"]), [])
        self.assertEqual(self.find(source=code % "Boat_Row", handwritten=["Boat_Sink"]),
                         ["boat.c: has code for Boat_Row, which the decompilation has no matching C for"])
        self.assertIn("Boat_Sink: the decompilation has matching C",
                      self.find(handwritten=["Boat_Sink"], Boat_Sink=(4, True))[0])
        self.assertIn("doesn't belong in the waiting list",
                      self.find(handwritten=["Boat_Stop"])[0])

    def test_document(self):
        document = wt.make_document(wt.read_parts(LIST), FUNCTIONS)
        self.assertIn("for 3 functions, 1,032 bytes,", document)
        self.assertIn("2 functions, 1,024 bytes.\n", document)
        self.assertIn("It also needs: Boats.", document)
        self.assertIn("## Oars\n\nNothing of its own. It needs: Boats.\n",
                      wt.make_document(wt.read_parts(LIST + "\n[Oars] also Boats\n"), FUNCTIONS))
        self.assertIn("| `Boat_Row` | 1,000 | Rows a boat |", document)


if __name__ == "__main__":
    unittest.main()
