#!/usr/bin/env python3
"""Check that libps2host stays usable for a port of any PS2 game.

Fails if a file in it, or a file's name, has something that belongs to one game:

  - the name of the game, of its makers, of this port or of the decompilation
  - a name from the decompilation: a function, a type, or a label such as
    func_00100000. The PS2's own library functions are allowed
  - an address of something in the game
  - a product code, or the name of a file on the disc that the port reads

It also fails if a file includes a header from outside the library that isn't
SDL's, the compiler's or the system's.

usage: check_library.py [FOLDER]
"""

import json
import re
import sys
from pathlib import Path

from platform_calls import CAPCOM, REGIONS, lookup

ROOT = Path(__file__).resolve().parent.parent
LIBRARY = ROOT / "libps2host"
DECOMP = ROOT / "god-hand-decomp"

WORDS = re.compile(r"god[ _-]?hand|chain[ _-]?yanker|capcom|clover|decomp|_DATA\b|\.AFS\b|\.FST\b"
                   r"|\bS[CL][A-Z]{2}[ _-]?\d{3}", re.IGNORECASE)
# Labels end in an address, such as func_00100000, or have one before another underscore.
LABEL = re.compile(r"(?:^|_|[a-z])(?:00)?[1-7][0-9A-F]{5}(?:_|$)")
IDENTIFIER = re.compile(r"\b[A-Za-z_]\w*")
NUMBER = re.compile(r"\b0x([0-9A-Fa-f]+)\b")
# A name after a brace further in is a member of a struct.
TYPE = re.compile(r"\b(?:struct|class|union|enum)\s+([A-Za-z_]\w*)\s*\{|^\}\s*([A-Za-z_]\w*)\s*;", re.MULTILINE)
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.MULTILINE)

# Folders of headers that come with SDL, the compiler and POSIX systems.
OUTSIDE = ("SDL3/", "sanitizer/", "sys/")

# Libraries whose names only mean something in this game. Sony's are the console's.
OWN = {"game", "sound-test", "cri", *CAPCOM}

# Words that the decompilation also uses as a name. `Vector` is its template for the standard library's std::vector.
ORDINARY = {"Vector"}


def game_names(decomp):
    """Return the names and the addresses of the game's own functions and types."""
    views = json.loads((decomp / "progress/code_views.json").read_text())
    starts = [region[0] for region in REGIONS]
    names = {name for address, name in zip(views["addr"], views["name"])
             if REGIONS[lookup(starts, address)][1] in OWN}
    for path in sorted((decomp / "include" / "godhand").rglob("*.h")):
        for match in TYPE.finditer(path.read_text(errors="replace")):
            names.add(match[1] or match[2])
    # Shorter ones are also ordinary words and letters.
    names = {name for name in names if len(name) >= 4} - ORDINARY
    symbols = (decomp / "config/symbol_addrs.txt").read_text()
    addresses = {int(a, 16) for a in re.findall(r"=\s*0x([0-9A-Fa-f]+)\s*;", symbols)} | set(views["addr"])
    return names, addresses


def problems(path, text, names, addresses):
    """Yield what's wrong with one file, as (line number, message). Line 0 is its name."""
    for number, line in enumerate([path, *text.splitlines()]):
        for match in WORDS.finditer(line):
            yield number, f"'{match[0]}' belongs to one game or port"
        for match in IDENTIFIER.finditer(line):
            if match[0] in names:
                yield number, f"'{match[0]}' is a name in the decompilation"
            elif LABEL.search(match[0]):
                yield number, f"'{match[0]}' is named after an address"
        for match in NUMBER.finditer(line):
            if int(match[1], 16) in addresses:
                yield number, f"'{match[0]}' is an address in the game"


def outside_includes(folder, path, text):
    for match in INCLUDE.finditer(text):
        kind, name = match.groups()
        if kind == '"':
            places = (path.parent, folder / "src", folder / "include")
            if not any((place / name).resolve().is_relative_to(folder) and (place / name).is_file() for place in places):
                yield text.count("\n", 0, match.start(2)) + 1, f'"{name}" isn\'t in the library'
        elif "/" in name and not name.startswith(OUTSIDE):
            yield text.count("\n", 0, match.start(2)) + 1, f"<{name}> isn't SDL's, the compiler's or the system's"


def check(folder, names, addresses):
    found = []
    for path in sorted(p for p in folder.rglob("*") if p.is_file()):
        text, name = path.read_text(errors="replace"), path.relative_to(folder).as_posix()
        for line, message in [*problems(name, text, names, addresses), *outside_includes(folder, path, text)]:
            found.append(f"{name}:{line}: {message}")
    return found


def main():
    folder = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else LIBRARY
    if not (folder / "CMakeLists.txt").is_file():
        print(f"error: {folder} isn't the library", file=sys.stderr)
        return 1
    found = check(folder, *game_names(DECOMP))
    for line in found:
        print(f"error: {line}", file=sys.stderr)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
