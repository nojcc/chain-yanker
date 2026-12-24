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

CONTENTS = {"abc/one.dat": b"first file" * 500, "abc/two.dat": b"", "top.bin": b"third"}


def make_afs(files):
    table, body = b"", b""
    start = 2048
    for data in files:
        table += struct.pack("<II", start + len(body), len(data))
        body += data + bytes(-len(data) % 2048)
    return (b"AFS\0" + struct.pack("<I", len(files)) + table).ljust(start, b"\0") + body


def make_list():
    names = b"abc\0one.dat\0two.dat\0top.bin\0"
    entries = [(1, 0, 36), (2, 20, 2), (3, 0, 0), (2, 4, 0), (2, 12, 1), (3, 0, 0)]
    head = b"FST\0" + struct.pack("<fII", 1.0, 16, 16 + len(names))
    return head + names + b"".join(struct.pack("<BBHII", kind, 0, 0, name, value) for kind, name, value in entries)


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

    def run_program(self, program, *arguments):
        done = subprocess.run([program, *map(str, arguments)], capture_output=True, encoding="utf-8", timeout=30,
                              cwd=self.folder)
        return done.returncode, done.stdout, done.stderr

    def start(self, *arguments):
        return self.run_program(PROGRAM, "--config", self.config, "--headless", "--frames", "5", *arguments)

    def files(self, *arguments):
        return self.run_program(FILES, "--config", self.config, *arguments)

    def test_game_is_not_set(self):
        code, _, error = self.start()
        self.assertEqual(code, 1)
        self.assertIn("isn't set", error)
        self.assertIn("--set-game FOLDER", error)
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

    def test_disc_image(self):
        image = self.folder / "game.iso"
        image.write_bytes(b"image")
        code, _, error = self.start("--game", image)
        self.assertEqual(code, 1)
        self.assertIn("disc image", error)

    def test_unknown_option(self):
        self.assertEqual(self.start("--unknown")[0], 2)
        self.assertEqual(self.start("--game")[0], 2)
        self.assertEqual(self.files()[0], 2)
        self.assertEqual(self.files("extract")[0], 2)

    def listed(self, *arguments):
        code, output, error = self.files(*arguments)
        self.assertEqual((code, error), (0, ""))
        return [tuple(line.split()) for line in output.splitlines()]

    def test_list(self):
        everything = [("0", "5000", "abc/one.dat"), ("1", "0", "abc/two.dat"), ("2", "5", "top.bin"),
                      ("3", "5", "unnamed-00003")]
        self.assertEqual(self.listed("--game", self.game, "list"), everything)
        self.assertEqual(self.listed("--game", self.game, "list", "ABC/*.d?t", "2"), everything[:3])
        self.assertEqual(self.files("--game", self.game, "list", "none")[0], 1)
        self.assertEqual(self.listed("--archive", self.game / "_DATA.AFS", "list", "2"), [("2", "5", "unnamed-00002")])

    def test_extract(self):
        out = self.folder / "out" / "deeper"
        self.assertEqual(self.files("--game", self.game, "extract", out)[0], 0)
        found = {path.relative_to(out).as_posix(): path.read_bytes() for path in out.rglob("*") if path.is_file()}
        self.assertEqual(found, {**CONTENTS, "unnamed-00003": b"extra"})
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
