import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import check_library as cl  # noqa: E402

NAMES, ADDRESSES = {"cThing", "MoveThing"}, {0x123450}


def messages(text, name="a.h"):
    return [line for line, _ in cl.problems(name, text, NAMES, ADDRESSES)]


class LibraryTest(unittest.TestCase):
    def test_names_from_one_game(self):
        for text in ("// for God Hand", "godhand", "GOD_HAND", "chain-yanker/bindings", "namespace ChainYanker {",
                     "the decompilation", '"_DATA.AFS"', "SLUS-21503", "SCES_123.45", "cThing* a;", "MoveThing();",
                     "func_00123456", "D_00312340", "Forward325C98_325DC0", "0x00123450", "0x123450"):
            self.assertEqual(set(messages("ok\n" + text)), {2}, text)

    def test_names_of_the_console(self):
        for text in ("StartThread(1);", "sceGsSyncV", "the DualShock 2's thing", "Something", "0x00000200", "kPadL1",
                     "SDL_GAMEPAD_BUTTON_SOUTH", "a hand of god", "60000 / 1001"):
            self.assertEqual(messages(text), [], text)

    def test_file_names(self):
        self.assertEqual(messages("", "src/cThing.cpp"), [0])

    def test_includes(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder).resolve()
            (folder / "library" / "src").mkdir(parents=True)
            (folder / "library" / "src" / "a.h").touch()
            (folder / "outside.h").touch()
            text = '#include "a.h"\n#include <SDL3/SDL.h>\n#include <vector>\n#include <sys/mman.h>\n#include "../../outside.h"\n#include <x/y.h>\n'
            found = cl.outside_includes(folder / "library", folder / "library" / "src" / "b.cpp", text)
            self.assertEqual([line for line, _ in found], [5, 6])

    def test_reads_the_decompilation(self):
        names, addresses = cl.game_names(cl.DECOMP)
        self.assertIn("MoveObj", names)
        self.assertIn("cHeap", names)
        self.assertNotIn("StartThread", names)
        self.assertNotIn("speed", names)  # a struct inside another
        self.assertNotIn("Vector", names)  # an ordinary word
        self.assertIn("StringVector", names)
        self.assertIn("cVec", names)
        self.assertIn(0x00100000, addresses)
