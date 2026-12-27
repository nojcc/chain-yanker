#!/usr/bin/env python3
"""Runs chain-yanker and chain-yanker-files on a small made-up game.

Usage: programs_test.py CHAIN_YANKER CHAIN_YANKER_FILES
"""

import os
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

PROGRAM, FILES = "", ""

CONTENTS = {"abc/one.dat": b"first file" * 500, "abc/two.dat": b"", "top.bin": b"third", "start.bin": bytes(64)}


def make_afs(files):
    table, body = b"", b""
    start = 2048
    for data in files:
        table += struct.pack("<II", start + len(body), len(data))
        body += data + bytes(-len(data) % 2048)
    return (b"AFS\0" + struct.pack("<I", len(files)) + table).ljust(start, b"\0") + body


def make_list():
    names = b"abc\0one.dat\0two.dat\0top.bin\0start.bin\0\0\0"
    entries = [(1, 0, 48), (2, 20, 2), (2, 28, 3), (3, 0, 0), (2, 4, 0), (2, 12, 1), (3, 0, 0)]
    head = b"FST\0" + struct.pack("<fII", 1.0, 16, 16 + len(names))
    return head + names + b"".join(struct.pack("<BBHII", kind, 0, 0, name, value) for kind, name, value in entries)


def make_pack(parts):
    """A pack of named parts. One that is None has no place."""
    start = (4 + len(parts) * 8 + 15) // 16 * 16
    places, names, body = b"", b"", b""
    for name, data in parts:
        places += struct.pack("<I", 0 if data is None else start + len(body))
        names += name.encode().ljust(4, b"\0")
        body += b"" if data is None else data + bytes(-len(data) % 16)
    return (struct.pack("<I", len(parts)) + places + names).ljust(start, b"\0") + body


DATA_START, DATA_END = 0x3BBF80, 0x460BA0  # where the game's program has its data


def make_program():
    """A PS2 program with made-up tables where the port looks for the game's. The rest of its data is zeros."""
    items, texts = {}, {}

    def text(value):
        if value not in texts:
            texts[value] = 0x430000 + len(texts) * 0x100
            items[texts[value]] = value.encode() + b"\0"
        return texts[value]

    def words(*values):
        return struct.pack(f"<{len(values)}I", *values)

    items[0x3C3BC8] = words(0, *[text("start.bin")] * 10)
    items[0x3C3BF8] = words(*(text(f"k{i}") for i in range(7)))
    items[0x3C3100] = words(*(text(f"b{i}") for i in range(7)))
    items[0x3C3C18] = b"abcdefghijklmnop"
    items[0x3C3CC4] = words(0x438000)
    items[0x438000] = words(0xFFFF)
    items[0x3C3D08] = words(1)
    items[0x3C3D10] = words(0, 1)
    items[0x3C3B60] = words(*[0x80808080] * 8)
    items[0x3C1180] = struct.pack("<IfIIf", 512, 512, 0, 448, 448)
    items[0x3C3CC8] = words(0, 0, 48)
    items[0x41EE70] = words(2, 1, 0, 20, 19)
    items[0x41EE88] = words(2, 1, 0, 20, 19)
    items[0x3C11AC] = words(0x3000, 0x3000)
    items[0x3C3D50] = words(*(1 << i % 24 for i in range(64))) * 2
    items[0x41DBB0] = words(0, 0, 0, 0x139090, 0, 0x139C88)
    for number, method in {2: 0x14A3E8, 5: 0x14AC90, 8: 0x107F58, 10: 0x108AB0}.items():
        items[0x41D220 + number * 8] = words(0, method)
    items[0x3C26C0] = words(0xFFFF0020, 0, 0, 0, 1, 0xFFFF)
    items[0x3C2380] = words(0x800000, 0x820000, 0x840000)
    for i, address in enumerate((0x3C23A4, 0x3C2558, 0x3C2648, 0x3C264C, 0x3C2F84, 0x3C2FB0)):
        items[address] = words(0x860000 + i * 0x20000)
    items[0x44D1C8] = words(0, 0, 0, 0, 0, 0x2D5610, 0, 0)
    items[0x3F2810] = words(0, 0x37D310)
    items[0x44B288] = words(0x754220, 0x754210)
    # The methods of scenery that the port has: drawing, queueing, whether it's hidden, starting and moving
    for number, method in ((2, 0x14A3E8), (4, 0x14AAB8), (6, 0x319848), (8, 0x3187D8), (10, 0x318B58)):
        items[0x450CE8 + number * 8] = words(0, method)
    for address, value in ((0x42C6B0, "another"), (0x42C6B8, "_DATA.AFS"), (0x42C6C8, "GODHAND.FST"),
                           (0x42C750, "\\"), (0x44E030, "/font/a"), (0x44E040, "/font/b"), (0x450540, "table"),
                           (0x44AD58, "table"), (0x450EC0, "%x/%x%02x"), (0x44AD60, "NUM"), (0x44AD68, "EN"), (0x44AD70, "OB"), (0x450AF8, "%d"),
                           (0x41ECC0, "%d %d"), (0x41ECD8, "%d %d %d %d"), (0x41ED08, "%X %X"), (0x41ED28, "%X %X"),
                           (0x41ED48, "%X %X"), (0x44AF70, "SET"), (0x44CE20, "word"), (0x44CE28, "x"), (0x44CE30, "y"),
                           (0x44CF68, "%s"), (0x44CFB8, "NSE"), (0x44D010, "%s%d"), (0x44D018, "%s%d"), (0x44D078, "t%d"), (0x44D088, "p%d"),
                           (0x44D0B0, "a%d"), (0x44D0C0, "s%d"), (0x44D0D8, "%s"),
                           (0x450EF0, "ALL"), (0x450EF8, "PIC"), (0x450F00, "OLD"), (0x450F08, "MOD"),
                           (0x44D248, "LIT"), (0x44D258, "lit1"), (0x44D260, "AR1"),
                           (0x44D268, "AR2"),
                           *((a, "player") for a in range(0x41B808, 0x41B8A0, 8)),
                           *((a, "film/x") for a in (0x44B290, 0x44B2A8, 0x44B2B8, 0x44B2D0, 0x44B2E0, 0x44B2F0)),
                           *((a, "film") for a in (0x44D160, 0x44D170, 0x44D178, 0x44D188)),
                           *((a, "lay/%s") for a in (0x44AF80, 0x44AF90, 0x44AFA8, 0x44AFC0, 0x44AFD8, 0x44AFF0,
                                                     0x44B008))):
        items[address] = value.encode() + b"\0"
    data = bytearray(DATA_END - DATA_START)
    for address, value in items.items():
        data[address - DATA_START:address - DATA_START + len(value)] = value
    head = b"\x7fELF\1\1".ljust(16, b"\0") + struct.pack("<HHIIIIIHHHHHH", 2, 8, 1, 0, 52, 0, 0, 52, 32, 1, 0, 0, 0)
    return head + struct.pack("<8I", 1, 84, DATA_START, DATA_START, len(data), len(data), 0, 0) + data


def make_disc(files):
    """Returns an image of a disc with these files in its outermost folder."""
    def entry(name, sector, size, flags=0):
        fields = struct.pack("<2xI", sector) + struct.pack(">I", sector) + struct.pack("<I", size) + struct.pack(">I", size)
        fields += struct.pack("<7xB6xB", flags, len(name)) + name
        fields += bytes(len(fields) % 2)
        return bytes([len(fields)]) + fields[1:]

    folder, data = [entry(name, 18, 2048, 2) for name in (b"\0", b"\1")], b""
    for name, contents in files.items():
        folder.append(entry(name.encode() + b";1", 19 + len(data) // 2048, len(contents)))
        data += contents + bytes(-len(contents) % 2048)
    description = b"\1CD001\1".ljust(156, b"\0") + folder[0]
    return bytes(16 * 2048) + b"".join(sector.ljust(2048, b"\0") for sector in (
        description, b"\xffCD001\1", b"".join(folder))) + data


class ProgramTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name).resolve()
        self.config = self.folder / "settings.ini"
        self.game = self.folder / "made up gäme"
        self.game.mkdir()
        # One more file than the list has names.
        (self.game / "_DATA.AFS").write_bytes(make_afs([*CONTENTS.values(), b"extra"]))
        (self.game / "GODHAND.FST").write_bytes(make_list())
        (self.game / "SLUS_215.03").write_bytes(make_program())

    def run_program(self, program, *arguments):
        done = subprocess.run([program, *map(str, arguments)], capture_output=True, encoding="utf-8", timeout=30,
                              cwd=self.folder)
        return done.returncode, done.stdout, done.stderr

    def start(self, *arguments):
        return self.run_program(PROGRAM, "--config", self.config, "--headless", "--frames", "5", *arguments)

    def files(self, *arguments):
        return self.run_program(FILES, "--config", self.config, *arguments)

    def test_licenses(self):
        for name in ("LICENSE", "NOTICE"):
            copy = Path(PROGRAM).parent / "licenses" / "libmpeg2" / name
            original = Path(__file__).resolve().parent.parent / "external" / "libmpeg2" / name
            self.assertEqual(copy.read_bytes(), original.read_bytes())

    def test_game_is_not_set(self):
        code, _, error = self.start()
        self.assertEqual(code, 1)
        self.assertIn("isn't set", error)
        self.assertIn("--set-game PATH", error)
        self.assertEqual(self.files("list")[0], 1)

    def test_game_for_one_run(self):
        self.assertEqual(self.start("--game", self.game)[0], 0)
        self.assertFalse(self.config.exists())

    def test_saved_game(self):
        self.config.write_text("# kept\nother = 1\ngame = /nowhere\n")
        # A path from the current folder is saved in full.
        self.assertEqual(self.run_program(PROGRAM, "--config", self.config, "--set-game", self.game.name)[0], 0)
        self.assertEqual(self.config.read_text(encoding="utf-8"), f"# kept\nother = 1\ngame = {self.game}\n")
        self.assertEqual(self.start()[0], 0)
        self.assertEqual(self.files("list")[0], 0)
        # The command line wins.
        code, _, error = self.start("--game", self.folder / "gone")
        self.assertEqual(code, 1)
        self.assertIn("gone", error)

    def test_missing_files(self):
        (self.game / "_DATA.AFS").unlink()
        code, _, error = self.start("--game", self.game)
        self.assertEqual(code, 1)
        self.assertIn("doesn't contain _DATA.AFS.", error)
        self.assertEqual(self.run_program(PROGRAM, "--config", self.config, "--set-game", self.game)[0], 1)
        self.assertFalse(self.config.exists())

    def test_other_version(self):
        (self.game / "SLUS_215.03").write_bytes(make_program().replace(b"GODHAND.FST", bytes(11)))
        code, _, error = self.start("--game", self.game)
        self.assertEqual(code, 1)
        self.assertIn("SLUS-21503", error)

    def test_calls(self):
        code, _, error = self.start("--game", self.game, "--list-calls")
        self.assertEqual(code, 0)
        self.assertRegex(error, r"(?m)^ *1  0x00397128  graphics +sceDmaReset \(0x1\)")
        self.assertNotEqual(self.start("--game", self.game, "--strict")[0], 0)

    def test_save_image(self):
        image = self.folder / "window.png"
        self.assertEqual(self.start("--game", self.game, "--save-image", image)[0], 0)
        self.assertEqual(image.read_bytes()[:8], b"\x89PNG\r\n\x1a\n")

    def test_video_settings(self):
        self.config.write_text(f"game = {self.game}\nresolution = 2\naspect = 16:9\nrenderer = gpu\n", encoding="utf-8")
        image = self.folder / "window.png"
        self.assertEqual(self.start("--save-image", image)[0], 0)
        self.assertEqual(struct.unpack(">II", image.read_bytes()[16:24]), (1280, 720))
        # The command line wins.
        self.assertEqual(self.start("--save-image", image, "--aspect", "4:3")[0], 0)
        self.assertEqual(struct.unpack(">II", image.read_bytes()[16:24]), (960, 720))
        for wrong in (("--resolution", "5"), ("--resolution", "2x"), ("--aspect", "1:1"), ("--aspect", "wide"),
                      ("--renderer", "other")):
            code, _, error = self.start(*wrong)
            self.assertEqual(code, 1)
            self.assertIn(wrong[1], error)

    def test_disc_image(self):
        image = self.folder / "game.iso"
        image.write_bytes(b"image")
        code, _, error = self.start("--game", image)
        self.assertEqual(code, 1)
        self.assertIn("isn't a disc image", error)
        image.write_bytes(make_disc({path.name: path.read_bytes() for path in sorted(self.game.iterdir())}))
        self.assertEqual(self.run_program(PROGRAM, "--config", self.config, "--set-game", image.name)[0], 0)
        self.assertEqual(self.config.read_text(encoding="utf-8"), f"game = {image}\n")
        self.assertEqual(self.start()[0], 0)
        self.assertEqual(self.listed("list"), self.listed("--game", self.game, "list"))

    def test_unknown_option(self):
        self.assertEqual(self.start("--unknown")[0], 2)
        self.assertEqual(self.start("--game")[0], 2)
        self.assertEqual(self.start("--room", "street")[0], 2)
        self.assertEqual(self.start("--place", "-1")[0], 2)
        self.assertEqual(self.start("--camera", "1,2,3,4")[0], 2)
        self.assertEqual(self.files()[0], 2)
        self.assertEqual(self.files("extract")[0], 2)

    def listed(self, *arguments):
        code, output, error = self.files(*arguments)
        self.assertEqual((code, error), (0, ""))
        return [tuple(line.split()) for line in output.splitlines()]

    def test_list(self):
        everything = [("0", "5000", "abc/one.dat"), ("1", "0", "abc/two.dat"), ("2", "5", "top.bin"),
                      ("3", "64", "start.bin"), ("4", "5", "unnamed-00004")]
        self.assertEqual(self.listed("--game", self.game, "list"), everything)
        self.assertEqual(self.listed("--game", self.game, "list", "ABC/*.d?t", "2"), everything[:3])
        self.assertEqual(self.files("--game", self.game, "list", "none")[0], 1)
        self.assertEqual(self.listed("--archive", self.game / "_DATA.AFS", "list", "2"), [("2", "5", "unnamed-00002")])

    def test_show(self):
        picture = struct.pack("<3I2H3xB2H24x", 176, 64, 64, 48, 16, 4, 16, 8) + bytes(64 + 64)
        motion = struct.pack("<4sHBx2BHIf", b"mtt", 3, 1, 0, 0, 1, 0, 0.5)
        pack = make_pack([("AB", b"TIM2".ljust(16, b"\0") + picture), ("C", None), ("D_1", make_pack([("", motion)]))])
        archive = self.folder / "archive"
        archive.write_bytes(make_afs([pack, make_afs([b"", b""]), b"other"]))
        self.assertEqual([" ".join(words) for words in self.listed("--archive", archive, "show")], [
            "0 unnamed-00000 pack of 3 parts",
            "0 AB texture, 16 by 8 pixels, 16 colours",
            "2 D_1 pack of 1 part",
            "0 motion, 3 frames, 1 track",
            "1 unnamed-00001 archive of 2 files",
            "2 unnamed-00002 5 bytes",
            "3 files: 2 packs, 1 texture, 0 models, 1 motion and 2 others",
        ])
        self.assertEqual(self.listed("--archive", archive, "show", "2")[0], ("2", "unnamed-00002", "5", "bytes"))

    def test_extract(self):
        out = self.folder / "out" / "deeper"
        self.assertEqual(self.files("--game", self.game, "extract", out)[0], 0)
        found = {path.relative_to(out).as_posix(): path.read_bytes() for path in out.rglob("*") if path.is_file()}
        self.assertEqual(found, {**CONTENTS, "unnamed-00004": b"extra"})
        # Nothing is overwritten.
        (out / "top.bin").write_bytes(b"mine")
        self.assertEqual(self.files("--game", self.game, "extract", out, "top.bin")[0], 1)
        self.assertEqual((out / "top.bin").read_bytes(), b"mine")

    def test_extract_into_a_repository(self):
        (self.folder / ".git").mkdir()
        out = self.folder / "a" / "b"
        code, _, error = self.files("--game", self.game, "extract", out)
        self.assertEqual(code, 1)
        self.assertIn("git repository", error)
        self.assertFalse(out.exists())


if __name__ == "__main__":
    PROGRAM, FILES = (os.path.abspath(path) for path in sys.argv[1:3])
    unittest.main(argv=sys.argv[:1])
