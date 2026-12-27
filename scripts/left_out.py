#!/usr/bin/env python3
"""Lists the functions of the game that the port only has an empty version of.

They're in chain-yanker/game/outside.c. The comment above a group of them says what the group is for, and the one
after a function says what the game's own version does. This checks that docs/left-out.md has the same list. With
--update-docs, it writes that file.

Usage: left_out.py [--update-docs]
"""

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "chain-yanker/game/outside.c"
DOCUMENT = ROOT / "docs/left-out.md"

START = """# Functions left empty

The game's code in the port calls {count} functions that the port doesn't have yet. `chain-yanker/game/outside.c` has an empty version of each. Most that return something return 0. The program ends, with the name, at one that needs a result that nothing can stand in for. The program's `--list-calls` option prints the name of each when the game first calls it.

This is all of them, by what they're for, with what the game's own version does. [Game code](game-code.md) describes what the port has. `python3 scripts/left_out.py --update-docs` makes this list from the comments in that file, and a test checks that it's up to date.
"""

# A group's comment starts a line. A function is one of the macros, or written out.
GROUP_RE = r"^/\*(?P<group>.*?)\*/$"
MACRO_RE = r"^(?:(?:NOTHING\(|ZERO\(|STOPS\(|WAITS\([^,]+, )(?P<macro>\w+),.*?\){2,}|OBJECT\((?P<object>\w+)\))[ \n]*(?:/\*(?P<does>.*?)\*/)?"
WRITTEN_RE = r"^\w[\w* ]*?(?P<written>\w+)\([^;{}]*?\)[ \n]*\{[ \n]*(?:/\*(?P<body>.*?)\*/)?"
ITEM_RE = re.compile(f"{GROUP_RE}|{MACRO_RE}|{WRITTEN_RE}", re.MULTILINE | re.DOTALL)


def clean(comment):
    """A comment's text, without the stars of its lines."""
    return " ".join(re.sub(r"^\s*\*", "", line).strip() for line in comment.splitlines()).strip()


def read_groups(text):
    """Returns [(what a group is for, [(function, what it does)])], and what's wrong."""
    groups, problems = [], []
    # The macros' definitions come first.
    for item in ITEM_RE.finditer(text, text.rindex("#define")):
        if item["group"] is not None:
            groups.append((clean(item["group"]), []))
            continue
        name, does = item["macro"] or item["object"] or item["written"], item["does"] or item["body"]
        if not groups:
            problems.append(f"{name}: isn't in a group")
        elif does is None:
            problems.append(f"{name}: no comment says what it does")
        else:
            groups[-1][1].append((name, clean(does)))
    count = len(re.findall(r"^(?:NOTHING|ZERO|STOPS|WAITS|OBJECT)\(|^    LEFT_OUT\(", text, re.MULTILINE))
    found = sum(len(functions) for _, functions in groups) + len(problems)
    if count != found:
        problems.append(f"{count} functions are empty, but only {found} can be read")
    return groups, problems


def make_document(groups):
    lines = [START.format(count=sum(len(functions) for _, functions in groups))]
    for purpose, functions in groups:
        title, _, more = purpose.partition(". ")
        lines.append(f"## {title}\n")
        if more:
            lines.append(more.rstrip(".") + ".\n")
        lines += ["| Function | In the game |", "|---|---|"]
        lines += [f"| `{name}` | {does[0].upper() + does[1:]} |" for name, does in functions]
        lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--update-docs", action="store_true", help="write docs/left-out.md")
    options = parser.parse_args()
    groups, problems = read_groups(SOURCE.read_text(encoding="utf-8"))
    document = make_document(groups)
    if not problems and options.update_docs:
        DOCUMENT.write_text(document, encoding="utf-8")
    elif not problems and (not DOCUMENT.exists() or DOCUMENT.read_text(encoding="utf-8") != document):
        problems.append("docs/left-out.md isn't up to date: run python3 scripts/left_out.py --update-docs")
    for problem in problems:
        print(f"error: {problem}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
