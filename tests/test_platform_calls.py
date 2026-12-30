import collections
import struct
import sys
import tempfile
import types
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import platform_calls as pc  # noqa: E402

LUI, ORI, SW, LW, JR_RA, NOP = 0x0F, 0x0D, 0x2B, 0x23, 0x03E00008, 0


def i_type(op, rs, rt, imm):
    return op << 26 | rs << 21 | rt << 16 | imm


def accesses(words):
    found = []

    def visit(address, word, state):
        base = state.get(word >> 21 & 31)
        if word >> 26 in pc.LOADS | pc.STORES and base:
            found.append((address, base[0] + pc.signed(word & 0xFFFF)))

    pc.trace(words, 0x1000, visit)
    return sorted(found)


class CommentTest(unittest.TestCase):
    def test_names_after_declarations(self):
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "src").mkdir()
            (Path(folder) / "include").mkdir()
            (Path(folder) / "include" / "a.h").write_text(
                "int func_00100000(int a);  /* sceBoatRow */\nint func_00100010(void); /* sceBoatStop: at once */\n"
                "int func_00100020(void);   /* BOAT */\nint func_00100030(void); /* stops: at once */\n"
                "int func_00100040(void);   /* stops the boat */\n")
            self.assertEqual(pc.Game.read_comments(Path(folder)),
                             {"func_00100000": "sceBoatRow", "func_00100010": "sceBoatStop"})


class TraceTest(unittest.TestCase):
    def test_follows_a_register_address(self):
        words = [i_type(LUI, 0, 2, 0x1000), i_type(ORI, 2, 2, 0x9000), i_type(SW, 2, 0, 0x20), JR_RA, NOP]
        self.assertEqual(accesses(words), [(0x1008, 0x10009020)])

    def test_delay_slot_and_branch_target(self):
        words = [i_type(LUI, 0, 2, 0x1200), i_type(4, 3, 0, 2), i_type(LW, 2, 4, 0x1000), NOP,
                 i_type(SW, 2, 0, 0x1010), JR_RA, NOP]
        self.assertEqual(accesses(words), [(0x1008, 0x12001000), (0x1010, 0x12001010)])

    def test_forgets_a_register_after_a_call(self):
        words = [i_type(LUI, 0, 2, 0x1000), 3 << 26, NOP, i_type(SW, 2, 0, 0), JR_RA, NOP]
        self.assertEqual(accesses(words), [])

    def test_forgets_a_register_that_differs_between_paths(self):
        words = [i_type(LUI, 0, 2, 0x1000), i_type(4, 3, 0, 2), NOP, i_type(LUI, 0, 2, 0x1200),
                 i_type(SW, 2, 0, 0), JR_RA, NOP]
        self.assertEqual(accesses(words), [])


class NameTest(unittest.TestCase):
    def test_placeholder_names(self):
        for name in ("func_00396008", "Tramp_GsGetIMR_3964A0", "StartThread_3B0BA8", "Obj3290_SetGlobal_D003D1400"):
            self.assertTrue(pc.MADE_UP.search(name), name)
        for name in ("sceGsSyncV", "SdeSystemVolSet", "CreateSema", "ADXT_Stop"):
            self.assertFalse(pc.MADE_UP.search(name), name)

    def test_hardware_blocks(self):
        self.assertEqual(pc.hardware_block(0xB0001000), (0x10001000, "Timers"))
        self.assertEqual(pc.hardware_block(0x12001000)[1], "GS privileged registers")
        self.assertIsNone(pc.hardware_block(0x00100000))


def make_module(words, symbols, relocations):
    """An SNR2 file with code at 0x100, symbols as (name, address) and relocations as (address, symbol)."""
    code = 0x100 + 4 * len(words)
    names = [name.encode() + b"\0" for name, _ in symbols]
    symbols_at = code + sum(map(len, names))
    relocations_at = symbols_at + 12 * len(symbols)
    data = struct.pack("<4s4I", b"SNR2", relocations_at, len(relocations), symbols_at, len(symbols)).ljust(0x100, b"\0")
    data += struct.pack(f"<{len(words)}I", *words) + b"".join(names)
    for i, (_, address) in enumerate(symbols):
        data += struct.pack("<III", code + sum(map(len, names[:i])), address, 0)
    for address, symbol in relocations:
        data += struct.pack("<IBHxxxxx", address, 4, symbol)
    return data


class ModuleTest(unittest.TestCase):
    def test_only_says_which_functions_a_module_needs(self):
        jump = 3 << 26
        words = [jump | 0x120 >> 2, NOP, jump | 0x120 >> 2, NOP, jump, NOP, JR_RA, NOP,  # menu
                 jump, NOP, JR_RA, NOP, JR_RA, NOP]  # sceMcRead, sceMcSeek
        symbols = [("menu", 0x100), ("sceMcRead", 0x120), ("sceMcSeek", 0x130), ("sceVu0Add", 0), ("WaitSema", 0)]
        game = types.SimpleNamespace(exports={"sceVu0Add": 0x300000, "WaitSema": 0x300100})
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "a.rel").write_bytes(make_module(words, symbols, [(0x110, 3), (0x120, 4)]))
            self.assertEqual(pc.scan_modules(game, Path(folder)), (1, {0x300000}, {"sceMcRead"}))

    def test_status(self):
        calls = collections.Counter
        self.assertEqual(pc.status(calls({"game": 1, "sound-test": 1}), False), "needed")
        self.assertEqual(pc.status(calls({"sound-test": 1}), True), "needed")
        self.assertEqual(pc.status(calls({"sound-test": 1, "cri": 2}), False), "excluded")
        self.assertEqual(pc.status(calls({"cri": 2}), False), "library only")


if __name__ == "__main__":
    unittest.main()
