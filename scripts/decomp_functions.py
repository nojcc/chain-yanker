#!/usr/bin/env python3
"""Write copies of the decompilation's files that hold only the functions the
port builds.

A file of the decompilation usually holds unrelated functions, most of which the
port can't build yet. chain-yanker/decomp-functions.txt lists the ones it does,
and decomp-library-functions.txt the ones that belong to the PS2's libraries.
Each copy keeps everything outside functions, and leaves every other function
blank, so line numbers stay the same.

chain-yanker/decomp-fixes.json lists edits to the copies, for code that's only
right when a pointer is 4 bytes. Each edit replaces text that must be in the copy
exactly once, so one that no longer applies stops the build. A file in both lists has
two copies, and an edit has to be in at least one of them.

The struct size and offset checks are removed from the copies and from the
headers, because the structs are larger with 8-byte pointers. The decompilation
itself is never modified.

The copies for the game go in src/, and those for the libraries in library/. Prints
the path of each copy.
"""

import argparse
import json
import re
from pathlib import Path

from compile_report import HEADER_SUFFIXES, ROOT, transform

DECOMP = ROOT / "god-hand-decomp"
FUNCTIONS = ROOT / "chain-yanker" / "decomp-functions.txt"
LIBRARY_FUNCTIONS = ROOT / "chain-yanker" / "decomp-library-functions.txt"
FIXES = ROOT / "chain-yanker" / "decomp-fixes.json"

# The decompilation puts this ahead of every function.
MARK_RE = re.compile(r'__attribute__\s*\(\(\s*section\s*\(\s*"\.text\.(\w+)"\s*\)\s*\)\)')
SKIP_RE = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'', re.S)

# Padding from a struct to the next field, such as [0x50 - sizeof(cIDBaseObj)].
PADDING_RE = re.compile(r"\[([^][;]*-\s*sizeof\s*\([^()]*\))\s*\]")

# A long is 64 bits on the PS2 but only 32 on some systems. A long long is 64 on all.
LONG_RE = re.compile(r"(?<!long )\blong\b(?!\s+(?:long|double)\b)")


def native(text):
    """The text for 8-byte pointers. A struct that outgrew the padding after it
    leaves none, which C can't express, so 1 byte stays."""
    text = LONG_RE.sub("long long", transform(text, "native"))
    return PADDING_RE.sub(r"[(long long)(\1) > 0 ? (\1) : 1]", text)


def end_of_function(text, start):
    """The position after the closing brace of the function that starts here."""
    depth = 0
    position = start
    while position < len(text):
        skipped = SKIP_RE.match(text, position)
        if skipped:
            position = skipped.end()
            continue
        character = text[position]
        position += 1
        if character == "{":
            depth += 1
        elif character == "}":
            depth -= 1
            if depth == 0:
                return position
        elif character == ";" and depth == 0:
            return position  # only a declaration
    raise ValueError("a function has no end")


def select(text, wanted):
    """The text with only the wanted functions. Raises ValueError if one is missing."""
    missing = set(wanted)
    parts, position = [], 0
    for mark in MARK_RE.finditer(text):
        if mark.start() < position:
            continue
        end = end_of_function(text, mark.end())
        parts.append(text[position:mark.start()])
        if mark[1] in wanted:
            missing.discard(mark[1])
            parts.append(text[mark.start():end])
        else:
            parts.append("\n" * text.count("\n", mark.start(), end))
        position = end
    if missing:
        raise ValueError(f"it doesn't have {', '.join(sorted(missing))}")
    return "".join(parts) + text[position:]


def fix(copies, edits):
    """Edit the copies of a file: the game's, the libraries', or both."""
    copies = list(copies)
    for edit in edits:
        counts = [text.count(edit["from"]) for text in copies]
        if sorted(set(counts)) not in ([1], [0, 1]):
            raise ValueError(f"a fix should apply once, but its text is there {max(counts)} times: {edit['from']}")
        copies = [text.replace(edit["from"], edit["to"]) for text in copies]
    return copies


def read_list(text):
    """The wanted functions by file, from lines of a file and its functions."""
    lines = [line.split() for line in text.splitlines() if line.strip() and not line.startswith("#")]
    return {line[0]: line[1:] for line in lines}


def write(path, text):
    """Keep an unchanged file as it is, so that nothing is rebuilt for it."""
    if not path.is_file() or path.read_text(encoding="utf-8", errors="surrogateescape") != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", errors="surrogateescape")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output_folder", type=Path, help="where the copies go")
    output = parser.parse_args().output_folder
    lists = {"src": read_list(FUNCTIONS.read_text(encoding="utf-8")),
             "library": read_list(LIBRARY_FUNCTIONS.read_text(encoding="utf-8"))}
    wanted = sorted(set().union(*lists.values()))
    fixes = json.loads(FIXES.read_text(encoding="utf-8"))["fixes"]
    unknown = {f["file"] for f in fixes} - set(wanted)
    if unknown:
        raise SystemExit(f"error: {FIXES.name} has fixes for files the port doesn't build: {', '.join(sorted(unknown))}")

    for path in sorted((DECOMP / "include").rglob("*")):
        if path.suffix in HEADER_SUFFIXES:
            text = path.read_text(encoding="utf-8", errors="surrogateescape")
            write(output / path.relative_to(DECOMP), native(text))
    for name in wanted:
        text = (DECOMP / "src" / name).read_text(encoding="utf-8", errors="surrogateescape")
        folders = [folder for folder, functions in lists.items() if name in functions]
        try:
            copies = fix([select(text, lists[folder][name]) for folder in folders], [f for f in fixes if f["file"] == name])
        except ValueError as error:
            raise SystemExit(f"error: {name}: {error}")
        for folder, copy in zip(folders, copies):
            path = output / folder / name
            write(path, native(copy))
            print(path.as_posix())


if __name__ == "__main__":
    main()
