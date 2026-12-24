#!/usr/bin/env python3
"""List what God Hand asks the PlayStation 2 for.

Reads the boot ELF and the relocatable modules (.rel files) from the player's
own copy of the game and counts the calls into each library. The output holds
only addresses, names, sizes and counts: no code or data from the game.

Function boundaries and names come from the decompilation. The game's own export
table, which its modules link against, overrides them where it has a name.

usage: platform_calls.py --elf SLUS_215.03 --modules DIR [--update-docs]
"""

import argparse
import bisect
import collections
import csv
import hashlib
import json
import re
import struct
from pathlib import Path

from compile_report import ROOT, excluded_ranges, replace_generated

# Start address and library of each run of code in the boot ELF. The linker kept
# every library in one piece. The boundaries come from the source file names in
# the decompilation's progress/unit_sources.json and from the function names.
REGIONS = [
    (0x100000, "game"), (0x30A2B0, "vu0"), (0x30AC38, "game"), (0x31DB70, "runtime"),
    (0x322748, "cri"), (0x372C68, "sound-layer"), (0x374980, "sde"), (0x3874C0, "runtime"), (0x394088, "sn"), (0x395058, "graphics"),
    (0x397630, "pad"), (0x3984D8, "files"), (0x399D70, "mpeg"), (0x3A11F8, "sif"),
    (0x3A1648, "runtime"), (0x3AF880, "kernel"), (0x3B2028, "sif"), (0x3B38D0, "files"),
    (0x3B58E0, "sif"), (0x3B63A0, "kernel"), (0x3B7FE0, "runtime"), (0x3B9B20, "cri"),
    (0x3BA978, "mpeg"), (0x3BAFB8, "runtime"),
]
EXCLUDED = excluded_ranges()
GAME = ("game", "sound-test")
SONY = {
    "graphics": "Graphics (libgraph, DMA, GS system calls)",
    "vu0": "VU0 math",
    "pad": "Pad",
    "files": "CD/DVD and files",
    "memcard": "Memory card",
    "sif": "IOP RPC (SIF) and IOP modules",
    "kernel": "Kernel (threads, semaphores, interrupts, timers, cache)",
    "mpeg": "IPU/MPEG",
}
CAPCOM = {
    "sde": "`Sde*` sound driver",
    "sound-layer": "Sound layer between ADX and the driver, original name unknown",
}
PLATFORM = {**SONY, "cri": "CRI ADX and Sofdec", **CAPCOM}
OTHER = {"sn": "SN Systems module loader and runtime", "runtime": "C and C++ runtime"}

SHORT = {"game": "game", "sound-test": "sound test", "vu0": "VU0 math", "graphics": "graphics", "pad": "pad",
         "files": "CD/DVD", "sif": "SIF", "kernel": "kernel", "mpeg": "IPU/MPEG", "cri": "CRI", "sde": "`Sde*`",
         "sound-layer": "sound layer", "sn": "SN runtime", "runtime": "C runtime"}

SIF_CALLS = re.compile(r"^(i?sce)?Sif|Interrupt2Iop|SbusIntcHandler|SetPgifHandler")
GS_CALLS = re.compile(r"^(SetGsCrt|i?Gs(Get|Put)IMR|[SG]etGs[HV]Param|SetVSyncFlag)$")
# Names the decompilation made up: placeholders, or a description plus an address.
MADE_UP = re.compile(r"^(func|D|Obj[0-9A-Z]{4}|Obj)_|^(Forward|Tramp|NoOp)|_[0-9A-F]{4,8}$")
LIBRARY_NAME = {
    "cri": re.compile(r"^(adx|aix|ax|mwply|mws|mwrsc|mwstm|sj|sf|sud|svm|srd|cvfs|cri|cft|dtr|dtx|dvci|htci|mfci|lsc|"
                      r"mpv|m2v|mps|uty|ps2rna|ac3|skg|rna)", re.I),
    "sde": re.compile(r"^(sde|vreg|str[A-Z])", re.I),
    "sound-layer": re.compile(r"$^"),
}

TIMERS = {0x00: "COUNT", 0x10: "MODE", 0x20: "COMP", 0x30: "HOLD"}
VIF = {0x00: "STAT", 0x10: "FBRST", 0x20: "ERR", 0x30: "MARK", 0x40: "CYCLE", 0x50: "MODE", 0x60: "NUM",
       0x70: "MASK", 0x80: "CODE", 0x90: "ITOPS", 0xA0: "BASE", 0xB0: "OFST", 0xC0: "TOPS", 0xD0: "ITOP", 0xE0: "TOP",
       **{0x100 + 0x10 * i: f"R{i}" for i in range(4)}, **{0x140 + 0x10 * i: f"C{i}" for i in range(4)}}
CHANNEL = {0x00: "CHCR", 0x10: "MADR", 0x20: "QWC", 0x30: "TADR", 0x40: "ASR0", 0x50: "ASR1", 0x80: "SADR"}
REGISTERS = {
    **{0x10000000 + 0x800 * t + o: f"T{t}_{n}" for t in range(4) for o, n in TIMERS.items()},
    0x10002000: "IPU_CMD", 0x10002010: "IPU_CTRL", 0x10002020: "IPU_BP", 0x10002030: "IPU_TOP",
    0x10003000: "GIF_CTRL", 0x10003010: "GIF_MODE", 0x10003020: "GIF_STAT", 0x10003040: "GIF_TAG0",
    0x10003050: "GIF_TAG1", 0x10003060: "GIF_TAG2", 0x10003070: "GIF_TAG3", 0x10003080: "GIF_CNT",
    0x10003090: "GIF_P3CNT", 0x100030A0: "GIF_P3TAG",
    **{0x10003800 + o: f"VIF0_{n}" for o, n in VIF.items()}, **{0x10003C00 + o: f"VIF1_{n}" for o, n in VIF.items()},
    0x10004000: "VIF0_FIFO", 0x10005000: "VIF1_FIFO", 0x10006000: "GIF_FIFO",
    0x10007000: "IPU_out_FIFO", 0x10007010: "IPU_in_FIFO",
    **{base + o: f"D{i}_{n}" for i, base in enumerate(
        [0x10008000, 0x10009000, 0x1000A000, 0x1000B000, 0x1000B400, 0x1000C000, 0x1000C400, 0x1000C800,
         0x1000D000, 0x1000D400]) for o, n in CHANNEL.items()},
    0x1000E000: "D_CTRL", 0x1000E010: "D_STAT", 0x1000E020: "D_PCR", 0x1000E030: "D_SQWC", 0x1000E040: "D_RBSR",
    0x1000E050: "D_RBOR", 0x1000E060: "D_STADR", 0x1000F000: "I_STAT", 0x1000F010: "I_MASK",
    0x1000F100: "SIO_LCR", 0x1000F110: "SIO_LSR", 0x1000F120: "SIO_IER", 0x1000F130: "SIO_ISR",
    0x1000F140: "SIO_FCR", 0x1000F150: "SIO_BGR", 0x1000F180: "SIO_TXFIFO", 0x1000F1C0: "SIO_RXFIFO",
    0x1000F200: "SB_MSCOM", 0x1000F210: "SB_SMCOM", 0x1000F220: "SB_MSFLG", 0x1000F230: "SB_SMFLG",
    0x1000F240: "SB_CTRL", 0x1000F260: "SB_BD6",
    0x1000F520: "D_ENABLER", 0x1000F590: "D_ENABLEW",
    0x12000000: "PMODE", 0x12000010: "SMODE1", 0x12000020: "SMODE2", 0x12000030: "SRFSH", 0x12000040: "SYNCH1",
    0x12000050: "SYNCH2", 0x12000060: "SYNCV", 0x12000070: "DISPFB1", 0x12000080: "DISPLAY1", 0x12000090: "DISPFB2",
    0x120000A0: "DISPLAY2", 0x120000B0: "EXTBUF", 0x120000C0: "EXTDATA", 0x120000D0: "EXTWRITE",
    0x120000E0: "BGCOLOR", 0x12001000: "CSR", 0x12001010: "IMR", 0x12001040: "BUSDIR", 0x12001080: "SIGLBLID",
}
BLOCKS = [(0x10000000, 0x2000, "Timers"), (0x10002000, 0x1000, "IPU"), (0x10003000, 0x800, "GIF"),
          (0x10003800, 0x400, "VIF0"), (0x10003C00, 0x400, "VIF1"), (0x10004000, 0x4000, "FIFOs"),
          (0x10008000, 0x6000, "DMA channels"), (0x1000E000, 0x1000, "DMA controller"),
          (0x1000F000, 0x100, "Interrupt controller"), (0x1000F100, 0x100, "Serial port"),
          (0x1000F200, 0x100, "SIF (SBUS)"), (0x1000F300, 0xD00, "Other EE registers"),
          (0x11000000, 0x10000, "VU memory"), (0x12000000, 0x2000, "GS privileged registers"),
          (0x70000000, 0x4000, "Scratchpad RAM")]
LOADS = {0x1A, 0x1B, 0x1E, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x31, 0x36, 0x37}
STORES = {0x1F, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x39, 0x3E, 0x3F}
NOT_GPR_LOADS = {0x31, 0x36}
COP2_LOADS_STORES = {0x36, 0x3E}


def signed(value):
    return value - 0x10000 if value & 0x8000 else value


def lookup(starts, address):
    return bisect.bisect_right(starts, address) - 1


def string_at(data, offset):
    return data[offset:data.index(b"\0", offset)].decode("latin-1")


class Snr2:
    """SN Systems' SNR2 container: a relocation table and a symbol table. Used
    by each module, and by the boot ELF's export table with absolute addresses."""

    def __init__(self, data, base=0):
        if data[:4] != b"SNR2":
            raise SystemExit("error: not an SNR2 file")
        self.data = data
        header = struct.unpack_from("<15I", data)
        self.symbols = []
        for i in range(header[4]):
            name, address = struct.unpack_from("<II", data, header[3] - base + 12 * i)
            self.symbols.append((string_at(data, name - base) if name else "", address))
        self.relocations = [struct.unpack_from("<IBH", data, header[1] - base + 12 * i) for i in range(header[2])]


class Elf:
    def __init__(self, path):
        self.data = path.read_bytes()
        offset = struct.unpack_from("<I", self.data, 0x20)[0]
        count, names = struct.unpack_from("<HH", self.data, 0x30)
        raw = [struct.unpack_from("<10I", self.data, offset + 40 * i) for i in range(count)]
        self.sections = [(string_at(self.data, raw[names][4] + s[0]), s[3], s[4], s[5]) for s in raw]
        self.by_name = {s[0]: s for s in self.sections}

    def section(self, name):
        _, address, offset, size = self.by_name[name]
        return address, self.data[offset:offset + size]


class Game:
    def __init__(self, elf_path, decomp):
        self.elf = Elf(elf_path)
        expected = json.loads((decomp / "config/versions.json").read_text())["versions"]["us"]["elf_sha256"]
        if hashlib.sha256(self.elf.data).hexdigest() != expected:
            raise SystemExit("error: this isn't the boot ELF the decompilation targets")
        self.base, text = self.elf.section(".text")
        self.words = struct.unpack(f"<{len(text) // 4}I", text)
        self.end = self.base + len(text)
        views = json.loads((decomp / "progress/code_views.json").read_text())
        self.symbols = dict(zip(views["addr"], views["name"]))
        self.starts = sorted(self.symbols)
        address, data = self.elf.section(".sndata")
        self.exports = {name: a for name, a in Snr2(data, address).symbols if name}
        self.export_names = {a: name for name, a in self.exports.items()}
        sources = json.loads((decomp / "progress/unit_sources.json").read_text())["files"]
        self.sources = {int(a, 16): file for file, unit in sources.items() for a in unit.get("functions", [])}
        self.comments = self.read_comments(decomp)
        self.region_starts = [r[0] for r in REGIONS]

    @staticmethod
    def read_comments(decomp):
        """Declarations such as `extern void func_003B1F28(...);  /* scePrintf */`."""
        pattern = re.compile(r"\b(\w+)\s*\([^;{}]*\)\s*;\s*/\*\s*([A-Za-z_]\w*)\s*\*/")
        found = collections.defaultdict(set)
        for top in ("src", "include"):
            for path in (decomp / top).rglob("*"):
                if path.suffix in (".c", ".cc", ".h"):
                    for name, meaning in pattern.findall(path.read_text(errors="replace")):
                        found[name].add(meaning)
        return {name: next(iter(m)) for name, m in found.items() if len(m) == 1}

    def owner(self, address):
        return self.starts[lookup(self.starts, address)]

    def library(self, address):
        if any(start <= address < end for start, end, _ in EXCLUDED):
            return "sound-test"
        return REGIONS[lookup(self.region_starts, address)][1]

    def name(self, address):
        """Return (name, where the name comes from, whether it can be trusted)."""
        symbol, library = self.symbols[address], self.library(address)
        if address in self.export_names:
            return self.export_names[address], "game's export table", True
        if MADE_UP.search(symbol):
            comment = self.comments.get(symbol)
            if comment and not MADE_UP.search(comment):
                return comment, "decompilation comment", True
            return symbol, "", False
        if library in LIBRARY_NAME and not LIBRARY_NAME[library].match(symbol):
            return symbol, "", False
        if symbol.startswith("EESyscall"):
            return symbol, "", False
        return symbol, "decompilation symbol", True

    def group(self, address):
        library, name = self.library(address), self.name(address)[0]
        if library == "kernel" and SIF_CALLS.search(name):
            return "sif"
        if library == "kernel" and GS_CALLS.search(name):
            return "graphics"
        return library


def direct_calls(game):
    """Yield (call site, function called) for every direct jump that leaves its function."""
    for i, word in enumerate(game.words):
        if word >> 26 in (2, 3):
            site, target = game.base + 4 * i, (word & 0x3FFFFFF) << 2
            if game.base <= target < game.end:
                callee = game.owner(target)
                if word >> 26 == 3 or callee != game.owner(site):
                    yield site, callee


def destination(word):
    """Return the general register an instruction writes, or None."""
    op, rs, rt, rd = word >> 26, word >> 21 & 31, word >> 16 & 31, word >> 11 & 31
    if op in (0x00, 0x1C):
        return rd
    if op in (0x10, 0x11, 0x12):
        return rt if rs in (0, 1, 2) else None
    if 0x08 <= op <= 0x0F or op in (0x18, 0x19) or (op in LOADS and op not in NOT_GPR_LOADS):
        return rt
    return None


def step(state, word):
    """Advance known register values over one instruction. A value is
    (address, exact); exact is False once something unknown was added to it."""
    op, rs, rt, rd, imm = word >> 26, word >> 21 & 31, word >> 16 & 31, word >> 11 & 31, word & 0xFFFF
    value = None
    left, right = state.get(rs), state.get(rt)
    if op == 0x0F:
        value = (imm << 16, True)
    elif op in (0x08, 0x09, 0x18, 0x19) and left:
        value = (left[0] + signed(imm) & 0xFFFFFFFF, left[1])
    elif op == 0x0D and left and left[1]:
        value = (left[0] | imm, True)
    elif op == 0 and word & 0x3F in (0x20, 0x21, 0x2C, 0x2D, 0x25):
        if left and right and left[1] and right[1]:
            value = (left[0] | right[0] if word & 0x3F == 0x25 else left[0] + right[0] & 0xFFFFFFFF, True)
        elif (left or right) and word & 0x3F != 0x25:
            known = max(filter(None, (left, right)))
            value = (known[0], False)
    target = destination(word)
    if target:
        state = dict(state)
        state.pop(target, None)
        if value:
            state[target] = value
    return state


def branch(word, address):
    """Return (targets, falls through, is a call), or None if not a branch."""
    op, rs, rt, funct = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0x3F
    relative = address + 4 + (signed(word & 0xFFFF) << 2)
    if op == 0 and funct == 8:
        return [], False, False
    if op == 0 and funct == 9:
        return [], True, True
    if op == 2:
        return [(word & 0x3FFFFFF) << 2], False, False
    if op == 3:
        return [], True, True
    if op == 1 and rt in (0, 1, 2, 3) or op in (4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17):
        return [relative], not (op == 4 and rs == rt), False
    if op in (0x10, 0x11, 0x12) and rs == 8:
        return [relative], True, False
    return None


CALL_CLOBBERED = set(range(1, 16)) | {24, 25, 31}


def trace(words, start, on_instruction):
    """Follow constant register values through one function."""
    count = len(words)
    entry = {0: {0: (0, True)}}
    seen = {}
    work = [0]
    unvisited = 0
    while True:
        if not work:
            # Code that only a jump table reaches: start again knowing nothing.
            while unvisited < count and unvisited in seen:
                unvisited += 1
            if unvisited == count:
                break
            entry[unvisited] = {0: (0, True)}
            work.append(unvisited)
        i = work.pop()
        state = entry[i]
        while i < count:
            if seen.get(i) == state:
                break
            seen[i] = state
            jump = branch(words[i], start + 4 * i)
            if jump is None:
                after, targets, falls = step(state, words[i]), [i + 1], True
            else:
                after = state
                if i + 1 < count:
                    seen[i + 1] = state
                    after = step(state, words[i + 1])
                if jump[2]:
                    after = {r: v for r, v in after.items() if r not in CALL_CLOBBERED}
                falls = jump[1]
                targets = [(t - start) // 4 for t in jump[0]] + ([i + 2] if falls else [])
            following = None
            for target in targets:
                if not 0 <= target < count:
                    continue
                known = entry.get(target)
                merged = after if known is None else {r: v for r, v in known.items() if after.get(r) == v}
                if known is None or merged != known:
                    entry[target] = merged
                    if following is None:
                        following = target
                    else:
                        work.append(target)
            if following is None:
                break
            i = following
            state = entry[i]
    for i, state in seen.items():
        on_instruction(start + 4 * i, words[i], state)


def hardware_block(address):
    physical = address if address >> 28 == 7 else address & 0x1FFFFFFF
    for base, size, title in BLOCKS:
        if base <= physical < base + size:
            return physical, title
    return None


def scan_constants(game):
    """Find hardware register accesses and library functions whose address is taken."""
    registers = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    taken = collections.defaultdict(set)
    functions = set(game.starts)
    for n, start in enumerate(game.starts):
        stop = game.starts[n + 1] if n + 1 < len(game.starts) else game.end
        library = game.library(start)

        def visit(address, word, state):
            op, value = word >> 26, state.get(word >> 21 & 31)
            if op in LOADS or op in STORES:
                if value:
                    place = hardware_block(value[0] + signed(word & 0xFFFF) & 0xFFFFFFFF)
                    if place:
                        key = place if value[1] else (place[0], place[1] + " (indexed)")
                        registers[key][library]["read" if op in LOADS else "write"] += 1
                        registers[key][library, "functions"][start] += 1
            elif op in (0x08, 0x09, 0x0D, 0x18, 0x19):
                made = step(state, word).get(word >> 16 & 31)
                if made and made[1] and made[0] in functions and word & 0xFFFF:
                    taken[made[0]].add(address)

        trace(game.words[(start - game.base) // 4:(stop - game.base) // 4], start, visit)
    return registers, taken


def count_module_register_accesses(folder):
    count = 0

    def visit(_, word, state):
        nonlocal count
        value = state.get(word >> 21 & 31)
        if value and (word >> 26 in LOADS or word >> 26 in STORES):
            count += hardware_block(value[0] + signed(word & 0xFFFF) & 0xFFFFFFFF) is not None

    for path in sorted(folder.glob("*.rel")):
        module = Snr2(path.read_bytes())
        starts = sorted({a & ~3 for _, a in module.symbols if a})
        for start, stop in zip(starts, starts[1:]):
            trace(struct.unpack_from(f"<{(stop - start) // 4}I", module.data, start), start, visit)
    return count


def scan_syscalls(game):
    """Return (site, number) for each syscall instruction."""
    found = []
    for i, word in enumerate(game.words):
        if word & 0xFC00003F == 0x0C:
            number = None
            for back in range(1, 6):
                before = game.words[i - back]
                if before >> 16 == 0x2403:  # addiu $v1, $zero, number
                    number = signed(before & 0xFFFF)
                    break
            found.append((game.base + 4 * i, number))
    return found


def scan_modules(game, folder):
    """Count the calls modules make into the boot ELF, and into Sony libraries
    linked into a module. Calls made by such a library are kept apart."""
    modules, imports, library_imports, inside = [], collections.Counter(), collections.Counter(), {}
    for path in sorted(folder.glob("*.rel")):
        module = Snr2(path.read_bytes())
        own = {a: n for n, a in module.symbols if a}
        starts = sorted(own)
        library = {a for a, n in own.items() if re.match(r"_?sce[A-Z]", n)}

        def in_library(offset):
            caller = lookup(starts, offset)
            return caller >= 0 and starts[caller] in library

        calls = collections.Counter()
        for site, kind, index in module.relocations:
            name, address = module.symbols[index]
            if kind == 4 and not address:
                if in_library(site):
                    library_imports[game.exports[name]] += 1
                else:
                    calls[name] += 1
        for name, count in calls.items():
            if name not in game.exports:
                raise SystemExit(f"error: {path.name} calls {name}, which the boot ELF doesn't export")
            imports[game.exports[name]] += count
        if library:
            uses = collections.Counter()
            for offset in range(0, starts[-1], 4):
                word = struct.unpack_from("<I", module.data, offset)[0]
                target = (word & 0x3FFFFFF) << 2
                if word >> 26 == 3 and target in library and not in_library(offset):
                    uses[target] += 1
            inside[path.name] = {own[a]: (a, uses[a]) for a in sorted(library)}
        platform = sum(c for n, c in calls.items() if game.group(game.exports[n]) in PLATFORM)
        modules.append((path.name, len(module.data), sum(1 for n, a in module.symbols if n and a),
                        sum(1 for n, a in module.symbols if n and not a), platform))
    return modules, imports, library_imports, inside


def scan(game, folder):
    calls = collections.defaultdict(collections.Counter)
    for site, callee in direct_calls(game):
        calls[callee][game.library(site)] += 1
    modules, imports, library_imports, inside = scan_modules(game, folder)
    registers, taken = scan_constants(game)
    in_data = collections.Counter()
    for name in (".data", ".rodata"):
        data = game.elf.section(name)[1]
        in_data.update(struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4]))

    rows = []
    for address in game.starts:
        group = game.group(address)
        if group in GAME:
            continue
        name, origin, known = game.name(address)
        by = calls[address]
        rows.append({
            "group": group, "address": f"0x{address:08X}", "name": name, "identified": "yes" if known else "no",
            "name_from": origin, "original_file": game.sources.get(address, ""),
            "game_calls": by["game"], "module_calls": imports[address], "sound_test_calls": by["sound-test"],
            "library_calls": library_imports[address] + sum(n for lib, n in by.items() if lib not in GAME),
            "other_library_calls": library_imports[address] + sum(n for lib, n in by.items() if lib not in GAME + (game.library(address),)),
            "address_taken_by_game": sum(game.library(site) in GAME for site in taken[address]),
            "address_in_data": in_data[address],
        })
    for module, functions in inside.items():
        for name, (offset, uses) in functions.items():
            rows.append({
                "group": "memcard" if "Mc" in name else "sif", "address": f"{module}+0x{offset:X}", "name": name,
                "identified": "yes", "name_from": "module's symbol table", "original_file": "", "game_calls": 0,
                "module_calls": uses, "sound_test_calls": 0, "library_calls": 0, "other_library_calls": 0,
                "address_taken_by_game": 0, "address_in_data": 0})
    pointers = collections.Counter(
        game.library(game.base + 4 * i) for i, w in enumerate(game.words) if w >> 26 == 0 and w & 0x3F == 9)
    vu0 = {game.owner(game.base + 4 * i) for i, w in enumerate(game.words)
           if (w >> 26 == 0x12 or w >> 26 in COP2_LOADS_STORES) and game.library(game.base + 4 * i) == "game"}
    return {"rows": rows, "calls": calls, "modules": modules, "registers": registers,
            "module_registers": count_module_register_accesses(folder), "pointers": pointers,
            "syscalls": scan_syscalls(game), "vu0_functions": len(vu0)}


def game_calls(row):
    return row["game_calls"] + row["module_calls"] + row["sound_test_calls"]


def table(head, rows):
    return "\n".join(["| " + " | ".join(head) + " |", "|" + "|".join("---" if i == 0 or h in ("Name", "Block", "Library", "Used by", "Status") else "---:"
                      for i, h in enumerate(head)) + "|"] + ["| " + " | ".join(map(str, r)) + " |" for r in rows])


def status(row):
    """Whether the port needs a function: `excluded` if only excluded code calls it."""
    if row["game_calls"] or row["module_calls"]:
        return "needed"
    return "excluded" if row["sound_test_calls"] else "library only"


def label(row):
    text = f"`{row['name']}`"
    if row["identified"] == "no":
        text += " (not identified" + (f", from {row['original_file']}" if row["original_file"] else "") + ")"
    return text


def summary_section(data):
    lines = []
    for group, title in {**PLATFORM, **OTHER}.items():
        used = [r for r in data["rows"] if r["group"] == group and game_calls(r)]
        needed = [r for r in used if status(r) == "needed"]
        lines.append((title, len(needed), sum(r["identified"] == "no" for r in needed),
                      sum(r["game_calls"] for r in needed), sum(r["module_calls"] for r in needed),
                      len(used) - len(needed)))
    head = ("Library", "Functions the port needs", "Not identified", "Calls: boot ELF", "Calls: modules",
            "Excluded functions")
    total = ["**Platform total**"] + [f"**{sum(l[i] for l in lines[:len(PLATFORM)])}**" for i in range(1, 6)]
    return table(head, lines[:len(PLATFORM)] + [total] + lines[len(PLATFORM):])


def main_section(data, groups):
    parts = []
    for group, title in groups.items():
        used = sorted((r for r in data["rows"] if r["group"] == group and game_calls(r)),
                      key=lambda r: (status(r) == "excluded", -r["game_calls"] - r["module_calls"],
                                     -r["sound_test_calls"], r["address"]))
        parts.append(f"### {title}\n")
        if not used:
            parts.append("The game never calls these functions directly.\n")
            continue
        parts.append(table(("Name", "Address", "Boot ELF", "Modules", "Sound test", "Status"),
                           [(label(r), r["address"], r["game_calls"], r["module_calls"], r["sound_test_calls"],
                             "**excluded**" if status(r) == "excluded" else "needed") for r in used]) + "\n")
    return "\n".join(parts)


def excluded_section(game):
    parts = []
    for start, end, _ in EXCLUDED:
        functions = [a for a in game.starts if start <= a < end]
        rows = [(f"`{game.symbols[a]}`", f"0x{a:08X}", "**excluded**") for a in functions]
        parts.append(f"### 0x{start:08X} to 0x{end - 1:08X}: {len(functions)} functions\n\n"
                     + table(("Name", "Address", "Status"), rows) + "\n")
    return "\n".join(parts)


def internal_section(data):
    parts = []
    for group, title in PLATFORM.items():
        used = sorted((r for r in data["rows"] if r["group"] == group and r["other_library_calls"]),
                      key=lambda r: (-r["other_library_calls"], r["address"]))
        if used:
            parts.append(f"### {title}\n\n" + table(
                ("Name", "Address", "Calls from other libraries", "Game calls it too"),
                [(label(r), r["address"], r["other_library_calls"], "yes" if status(r) == "needed" else "no") for r in used])
                + "\n")
    return "\n".join(parts)


def syscall_section(game, data):
    rows = []
    for site, number in data["syscalls"]:
        owner = game.owner(site)
        name, _, known = game.name(owner)
        by = data["calls"][owner]
        shown = "not found" if number is None else (f"-0x{-number:02X}" if number < 0 else f"0x{number:02X}")
        if by or not 0x3AF880 <= owner < 0x3B0130:
            rows.append((f"`{name}`" + ("" if known else " (not identified)"), shown, f"0x{site:08X}",
                         sum(by[g] for g in GAME), sum(n for g, n in by.items() if g not in GAME)))
    unused = len(data["syscalls"]) - len(rows)
    return (table(("Name", "System call", "Instruction at", "Calls from the game", "Calls from libraries"), rows)
            + f"\n\nThe other {unused} of the {len(data['syscalls'])} `syscall` instructions are in wrapper functions "
            "that nothing in the boot ELF calls directly.")


def register_section(game, data):
    grouped = collections.defaultdict(list)
    for (address, block), users in data["registers"].items():
        grouped[block].append((address, users))
    order = {title: i for i, (_, _, title) in enumerate(BLOCKS)}
    rows = []
    for block in sorted(grouped, key=lambda b: (order[b.replace(" (indexed)", "")], b)):
        for address, users in sorted(grouped[block], key=lambda item: item[0]):
            libraries = [k for k in users if isinstance(k, str)]
            inside = [k for k in libraries if k in GAME]
            count = lambda keys, kind: sum(users[k][kind] for k in keys)
            others = [k for k in libraries if k not in GAME]
            rows.append((block, f"0x{address:08X}", f"`{REGISTERS[address]}`" if address in REGISTERS else "",
                         count(inside, "read"), count(inside, "write"), count(others, "read"), count(others, "write"),
                         ", ".join(sorted(SHORT[k] for k in libraries))))
    return table(("Block", "Address", "Register", "Game reads", "Game writes", "Library reads", "Library writes",
                  "Used by"), rows) + ("\n\nAccesses found in the relocatable modules: "
                                       f"{data['module_registers']}.")


def microprogram_section(game):
    rows = [(f"`{name}`", f"{size:,}") for name, _, _, size in game.elf.sections if name.startswith(".DVP.overlay")]
    total = sum(s[3] for s in game.elf.sections if s[0].startswith(".DVP.overlay"))
    return table(("Section", "Bytes"), rows) + f"\n\n{len(rows)} sections, {total:,} bytes."


def module_section(data):
    rows = [(f"`{n}`", f"{s:,}", d, i, p) for n, s, d, i, p in data["modules"]]
    return (table(("Module", "Bytes", "Symbols it defines", "Symbols it imports", "Platform calls to the boot ELF"),
                  rows) + f"\n\n{len(rows)} modules, {sum(m[1] for m in data['modules']):,} bytes.")


def loader_section(game, data):
    rows = []
    for address in game.starts:
        symbol = game.symbols[address]
        if "RelSys" in symbol or re.match(r"sn(Init)?Dll", symbol):
            by = data["calls"][address]
            rows.append((f"`{game.name(address)[0]}`", f"0x{address:08X}", sum(by[g] for g in GAME)))
    return table(("Name", "Address", "Calls from the game"), rows)


def blind_spots(data):
    pointers = data["pointers"]
    platform = [r for r in data["rows"] if r["group"] in PLATFORM]
    taken = [r for r in platform if r["address_taken_by_game"]]
    in_data = [r for r in platform if r["address_in_data"]]
    names = ", ".join(f"`{r['name']}`" for r in taken)
    return "\n".join([
        f"- Calls through a register (function pointers and vtables): {sum(pointers.values()):,} call sites, "
        f"{pointers['game']:,} of them in game code the port keeps. Their targets aren't known.",
        f"- {len(taken)} platform functions have their address taken in game code. A function whose address is taken could be called through a pointer"
        + (f": {names}." if names else "."),
        f"- {len(in_data)} platform functions have an address that appears as a word in `.data` or `.rodata`. "
        "Some of these words may be unrelated numbers.",
        f"- {data['vu0_functions']:,} game functions use VU0 instructions directly, without calling a library.",
    ])


def main():
    parser = argparse.ArgumentParser(description="List what God Hand asks the PlayStation 2 for.")
    parser.add_argument("--elf", type=Path, required=True, help="SLUS_215.03 from your copy of the game")
    parser.add_argument("--modules", type=Path, required=True, help="folder with the game's .rel files")
    parser.add_argument("--decomp", type=Path, default=ROOT / "god-hand-decomp", help="decompilation checkout")
    parser.add_argument("--update-docs", action="store_true", help="refresh the lists in docs/")
    args = parser.parse_args()

    game = Game(args.elf, args.decomp)
    data = scan(game, args.modules)
    print(summary_section(data))
    print("\n" + blind_spots(data))
    if args.update_docs:
        docs = ROOT / "docs"
        replace_generated(docs / "platform-calls.md", {
            "summary": summary_section(data), "sony": main_section(data, SONY),
            "cri": main_section(data, {"cri": PLATFORM["cri"]}), "capcom": main_section(data, CAPCOM),
            "excluded": excluded_section(game), "blind-spots": blind_spots(data), "internal": internal_section(data),
            "syscalls": syscall_section(game, data), "registers": register_section(game, data),
            "microprograms": microprogram_section(game), "loader": loader_section(game, data),
            "modules": module_section(data)})
        with open(docs / "platform-calls.csv", "w", encoding="utf-8", newline="") as handle:
            writer = csv.DictWriter(handle, [*data["rows"][0], "status"], restval=0, lineterminator="\n")
            writer.writeheader()
            writer.writerows({**r, "status": status(r)} for r in data["rows"] if r["group"] in PLATFORM and
                             (game_calls(r) or r["library_calls"] or r["address_taken_by_game"]))
            for address in game.starts:
                if game.library(address) == "sound-test":
                    writer.writerow({"group": "sound-test", "address": f"0x{address:08X}",
                                     "name": game.symbols[address], "identified": "", "name_from": "",
                                     "original_file": game.sources.get(address, ""), "status": "excluded"})


if __name__ == "__main__":
    main()
