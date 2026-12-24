import sys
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


if __name__ == "__main__":
    unittest.main()
