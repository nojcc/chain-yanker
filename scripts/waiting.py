#!/usr/bin/env python3
"""Lists the functions of the game that the port waits for, by the part of the game that needs them.

All of the game's code in the port comes from functions that the decompilation has matching C for, except the
handwritten assembly functions listed in chain-yanker/handwritten.txt. This checks that:

- the decompilation has no matching C yet for the functions in chain-yanker/waiting.txt. If it does, the port can use it
- the decompilation has no matching C yet for the functions in chain-yanker/handwritten.txt. If it does, the port can
  use that instead of the translation
- the port has no code of its own for a function that the decompilation doesn't have, other than those that the file
  says it replaces, those of the PS2's libraries, which are in docs/stand-ins.csv, and the handwritten ones
- the program names the functions that it can't start without
- docs/waiting.md has the same list. With --update-docs, it writes that file.

Usage: waiting.py [--update-docs]
"""

import argparse
import csv
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIST = ROOT / "chain-yanker/waiting.txt"
HANDWRITTEN = ROOT / "chain-yanker/handwritten.txt"
PROGRAM = ROOT / "chain-yanker/game/loop.c"
EMPTY = ROOT / "chain-yanker/game/outside.c"
LIBRARIES = ROOT / "docs/stand-ins.csv"
REPORT = ROOT / "god-hand-decomp/progress/report.json"
DOCUMENT = ROOT / "docs/waiting.md"

START = """# What the port waits for

All of the game's code in the port comes from functions that the [decompilation](https://github.com/LucasPicoli/god-hand-decomp) has matching C for, except a few that were handwritten assembly in the original and that the port translates. It doesn't have C yet for {count} functions, {bytes} bytes, that the parts of the game below need. A part also needs what it names in its first line. These are the functions that are known to be missing: a part can turn out to need more, because the game calls many functions through tables.

[Functions left empty](left-out.md) lists what the port's code calls and doesn't have, for whatever reason. `python3 scripts/waiting.py --update-docs` makes this list from `chain-yanker/waiting.txt`. A test checks it, and fails once the decompilation has one of these functions.
"""


def read_functions(path):
    """Returns {name: (size, whether its C matches)} from the decompilation's report."""
    found = {}
    for unit in json.loads(path.read_text(encoding="utf-8"))["units"]:
        for function in unit.get("functions", []):
            found[function["name"]] = (int(function["size"]), function.get("fuzzy_match_percent", 0) >= 100)
    return found


def read_parts(text):
    """Returns [(title, [other parts it needs], [(function, what it does)])]."""
    parts = []
    for line in text.splitlines():
        if line.startswith("["):
            title, _, also = line[1:].partition("]")
            parts.append((title, [name.strip() for name in also.replace(" also ", "", 1).split(",") if name], []))
        elif line and not line.startswith("#"):
            parts[-1][2].append(tuple(line.split(" ", 1)))
    return parts


def own_functions(text):
    """The names of the functions that a C file has code for."""
    return re.findall(r"^\w[\w* ]*?\b(\w+)\([^;{}]*\)\s*\{", text, re.MULTILINE)


def is_replaced(title):
    return title.startswith("Replaced")


def names_in(parts, replaced):
    """The functions in the parts that the port replaces, or in the ones that it waits for."""
    return {name for title, _, needed in parts if is_replaced(title) == replaced for name, _ in needed}


def read_handwritten(text):
    """The names of the handwritten assembly functions the port may translate."""
    return [line for line in text.splitlines() if line and not line.startswith("#")]


def find_problems(parts, functions, program, sources, libraries, handwritten=()):
    """sources is {file: its text}, for the C that the port has of its own. libraries has the PS2's own functions.
    handwritten has the names of the assembly functions the port may translate."""
    problems = []
    titles = [title for title, _, _ in parts]
    handwritten = list(handwritten)
    waiting = names_in(parts, False)
    for title, also, needed in parts:
        problems += [f"{title}: there's no part called {other}" for other in also if other not in titles]
        problems += [f"{name}: the decompilation has no such function" for name, _ in needed if name not in functions]
    for name in sorted(waiting):
        if functions.get(name, (0, False))[1]:
            problems.append(f"{name}: the decompilation has matching C for it now, so the port can use that")
    for name in handwritten:
        if name not in functions:
            problems.append(f"{name}: the decompilation has no such function")
        elif functions[name][1]:
            problems.append(f"{name}: the decompilation has matching C for it now, so the port can use that")
        if name in waiting:
            problems.append(f"{name}: is handwritten assembly the port translates, so it doesn't belong in the waiting list")
    if re.findall(r'"\\n  (\w+)"', program) != [name for name, _ in parts[0][2]]:
        problems.append("chain-yanker/game/loop.c doesn't name the same functions as the first part")
    allowed = names_in(parts, True) | libraries | set(handwritten)
    for path, text in sources.items():
        for name in own_functions(text):
            if name in functions and not functions[name][1] and name not in allowed:
                problems.append(f"{path}: has code for {name}, which the decompilation has no matching C for")
    return problems


def make_document(parts, functions):
    names = names_in(parts, False)
    total = sum(functions[name][0] for name in names)
    lines = [START.format(count=len(names), bytes=f"{total:,}")]
    for title, also, needed in parts:
        size = sum(functions[name][0] for name, _ in needed)
        lines.append(f"## {title}\n")
        if not needed:
            lines.append(f"Nothing of its own. It needs: {'; '.join(also)}.\n")
            continue
        line = f"{len(needed)} function{'s' * (len(needed) != 1)}, {size:,} bytes."
        if also:
            line += f" It also needs: {'; '.join(also)}."
        if is_replaced(title):
            line += " The port has code of its own for these, because they belong to the PS2's hardware or system."
        lines += [line + "\n", "| Function | Bytes | What it does |", "|---|---:|---|"]
        lines += [f"| `{name}` | {functions[name][0]:,} | {does[0].upper() + does[1:]} |" for name, does in needed]
        lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--update-docs", action="store_true", help="write docs/waiting.md")
    options = parser.parse_args()
    parts = read_parts(LIST.read_text(encoding="utf-8"))
    functions = read_functions(REPORT)
    sources = {path.relative_to(ROOT).as_posix(): path.read_text(encoding="utf-8")
               for folder in ("game", "bindings") for path in sorted((ROOT / "chain-yanker" / folder).rglob("*.c*"))
               if path != EMPTY}
    with LIBRARIES.open(encoding="utf-8", newline="") as file:
        libraries = {row["name"] for row in csv.DictReader(file)}
    handwritten = read_handwritten(HANDWRITTEN.read_text(encoding="utf-8"))
    problems = find_problems(parts, functions, PROGRAM.read_text(encoding="utf-8"), sources, libraries, handwritten)
    if not problems:
        document = make_document(parts, functions)
        if options.update_docs:
            DOCUMENT.write_text(document, encoding="utf-8")
        elif not DOCUMENT.exists() or DOCUMENT.read_text(encoding="utf-8") != document:
            problems.append("docs/waiting.md isn't up to date: run python3 scripts/waiting.py --update-docs")
    for problem in problems:
        print(f"error: {problem}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
