#!/usr/bin/env python3
"""Check the stand-ins for the PS2 library functions the game calls.

Every function that docs/platform-calls.csv marks as needed must have exactly
one stand-in in chain-yanker/platform/libps2, declared in one of its headers.

- If a header in the decompilation declares the function, the stand-in must have
  the same signature.
- Otherwise the stand-in must be marked PS2_UNCONFIRMED. If the decompilation's
  source files define or declare the function, its signature must agree with one
  of them, except that a pointer can replace an integer where any of them has a
  pointer: on the PS2, both are 4 bytes.

Exits with status 1 if anything is wrong.

usage: stand_ins.py [--update-docs]
"""

import argparse
import collections
import csv
import json
import re
import sys
from pathlib import Path

from compile_report import ROOT, replace_generated

DECOMP = ROOT / "god-hand-decomp"
LIBPS2 = ROOT / "chain-yanker" / "platform" / "libps2"
CALLS = ROOT / "docs" / "platform-calls.csv"
DOC = ROOT / "docs" / "stand-ins.md"
DOC_CSV = ROOT / "docs" / "stand-ins.csv"

BASE_TYPES = {"void", "char", "short", "int", "long", "float", "double", "signed", "unsigned"}
# long is 8 bytes on the PS2, but only 4 on 64-bit Windows, so stand-ins use long long.
SAME_TYPE = {
    "unsigned": "unsigned int", "u_int": "unsigned int", "u_long": "unsigned long long", "Sint32": "int",
    "long": "long long", "long int": "long long", "unsigned long": "unsigned long long",
}
DECLARATION = re.compile(
    r"(?<![\w*])(?P<type>(?:\w+[ \t\n]+|\w*[ \t\n]*\*[ \t\n]*)+)(?P<name>\w+)[ \t\n]*"
    r"\((?P<params>[^(){};]*(?:\([^()]*\)[^(){};]*)*)\)[ \t\n]*(?P<end>[;{])")
NOT_TYPES = {"return", "else", "goto", "case", "do", "sizeof", "typedef"}

Signature = collections.namedtuple("Signature", "result params")
# unconfirmed is only used for stand-ins.
Declaration = collections.namedtuple("Declaration", "name signature text is_definition unconfirmed")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)
    text = re.sub(r"^[ \t]*#(?:[^\n\\]|\\.)*", "", text, flags=re.M | re.S)
    text = re.sub(r'extern\s+"C"\s*\{?|\bPS2_(?:BEGIN|END)_DECLS\b', " ", text)
    return re.sub(r"__attribute__\s*\(\((?:[^()]|\([^()]*\))*\)\)", " ", text)


def normalize(type_text, is_param):
    """A type without its parameter name, in one spelling."""
    if "(" in type_text:
        return "function *"
    words = re.findall(r"\w+|\*|\.\.\.", re.sub(r"\[\w*\]", " * ", type_text))
    words = [w for w in words if w not in ("extern", "static", "inline", "__inline__", "struct", "PS2_UNCONFIRMED")]
    if is_param and len(words) > 1 and words[-1] not in BASE_TYPES and words[-1] != "*":
        words.pop()
    if "*" not in words:
        words = [w for w in words if w not in ("const", "volatile")]
    text = " ".join(words)
    return SAME_TYPE.get(text, text)


def parse_signature(result, params):
    parts = [p.strip() for p in params.split(",")]
    if parts in ([""], ["void"]):
        parts = []
    return Signature(normalize(result, False), tuple(normalize(p, True) for p in parts))


def declarations(text):
    """Every function declared or defined in C or C++ source text."""
    for match in DECLARATION.finditer(strip_comments(text)):
        words = match["type"].split()
        if not NOT_TYPES.isdisjoint(words):
            continue
        signature = parse_signature(match["type"], match["params"])
        if not signature.result:
            continue
        shown = [w for w in words if w not in ("extern", "PS2_UNCONFIRMED")]
        shown = f"{' '.join(shown)} {match['name']}({' '.join(match['params'].split())})"
        yield Declaration(match["name"], signature, shown, match["end"] == "{", "PS2_UNCONFIRMED" in words)


def is_pointer(type_text):
    return "*" in type_text


def agrees(signature, known):
    """Whether an unconfirmed signature agrees with what the source files say."""

    def matches(ours, theirs, others):
        if ours == theirs or is_pointer(ours) and is_pointer(theirs):
            return True
        return is_pointer(ours) and any(is_pointer(other) for other in others)

    for base in known:
        if len(base.params) != len(signature.params):
            continue
        alike = [k for k in known if len(k.params) == len(base.params)]
        # Source files that ignore a result often declare the function as void.
        if not any(matches(signature.result, k.result, []) for k in known):
            continue
        if all(matches(ours, theirs, [k.params[i] for k in alike])
               for i, (ours, theirs) in enumerate(zip(signature.params, base.params))):
            return True
    return False


def check_function(name, standin, in_headers, in_sources):
    """Problems with one stand-in, and where its signature comes from."""
    if in_headers:
        if standin.signature not in in_headers:
            return [f"{name}: its signature differs from the decompilation's header"], "header"
        return [], "header"
    origin = "source" if in_sources else "none"
    problems = []
    if not standin.unconfirmed:
        problems.append(f"{name}: no header in the decompilation declares it, so it needs PS2_UNCONFIRMED")
    if in_sources and not agrees(standin.signature, in_sources):
        problems.append(f"{name}: its signature differs from the decompilation's source files")
    return problems, origin


def check(needed, symbols, headers, sources, decomp_headers, decomp_sources):
    """Compare the stand-ins with the list. Returns the problems, notes and rows."""
    problems, notes, rows = [], [], []
    declared = collections.defaultdict(list)
    defined = collections.Counter()
    aliases = {}
    for text in headers:
        aliases.update(re.findall(r"^#define (\w+) (\w+)$", text, flags=re.M))
        for d in declarations(text):
            declared[d.name].append(d)
    for text in sources:
        defined.update(d.name for d in declarations(text) if d.is_definition and "static" not in d.text.split())

    for row in needed:
        name, symbol = row["name"], symbols.get(row["address"], row["name"])
        for count, what in ((len(declared[name]), "declarations"), (defined[name], "stand-ins")):
            if count != 1:
                problems.append(f"{name}: expected 1, found {count} {what}")
        if len(declared[name]) != 1:
            continue
        names = {name, symbol, aliases.get(name, name)}
        in_headers = [s for n in sorted(names) for s in decomp_headers.get(n, [])]
        in_sources = [s for n in sorted(names) for s in decomp_sources.get(n, [])]
        standin = declared[name][0]
        found, origin = check_function(name, standin, in_headers, in_sources)
        problems += found
        if in_headers and standin.unconfirmed:
            notes.append(f"{name}: a header in the decompilation now declares it, so PS2_UNCONFIRMED can go")
        if symbol != aliases.get(name, name):
            notes.append(f"{name}: the decompilation now calls it {symbol}")
        rows.append({"group": row["group"], "address": row["address"], "name": name,
                     "signature": standin.text, "confirmed": "yes" if origin == "header" else "no",
                     "declared_in": {"header": "header", "source": "source files", "none": "nowhere"}[origin]})

    for name in sorted((set(declared) | set(defined)) - {r["name"] for r in needed} - {"Ps2_LogFirstCall"}):
        problems.append(f"{name}: has a stand-in, but isn't a function the port needs")
    return problems, notes, rows


def signatures(paths, wanted):
    found = collections.defaultdict(list)
    for path in paths:
        text = path.read_text(errors="replace")
        if wanted.isdisjoint(re.findall(r"\w+", text)):
            continue
        for d in declarations(text):
            if d.name in wanted:
                found[d.name].append(d.signature)
    return found


def summary(rows):
    lines = ["| Library | Stand-ins | Confirmed | Unconfirmed: from source files | Unconfirmed: declared nowhere |",
             "|---|---:|---:|---:|---:|"]
    total = collections.Counter()
    for group in dict.fromkeys(r["group"] for r in rows):
        count = collections.Counter(r["declared_in"] for r in rows if r["group"] == group)
        total += count
        lines.append(f"| {group} | {sum(count.values())} | {count['header']} | {count['source files']} "
                     f"| {count['nowhere']} |")
    lines.append(f"| **Total** | **{sum(total.values())}** | **{total['header']}** | **{total['source files']}** "
                 f"| **{total['nowhere']}** |")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--update-docs", action="store_true", help="refresh the tables in docs/")
    args = parser.parse_args()

    with CALLS.open(newline="") as file:
        needed = [row for row in csv.DictReader(file) if row["status"] == "needed"]
    views = json.loads((DECOMP / "progress" / "code_views.json").read_text())
    symbols = {f"0x{address:08X}": name for address, name in zip(views["addr"], views["name"])}
    wanted = {row["name"] for row in needed} | {symbols[r["address"]] for r in needed if r["address"] in symbols}
    source_paths = [p for p in sorted((DECOMP / "src").rglob("*")) if p.suffix in (".c", ".cc")]
    problems, notes, rows = check(
        needed, symbols,
        [p.read_text() for p in sorted((LIBPS2 / "include").rglob("*.h"))],
        [p.read_text() for p in sorted(LIBPS2.glob("*.c"))],
        signatures(sorted((DECOMP / "include").rglob("*.h")), wanted), signatures(source_paths, wanted))

    print(summary(rows))
    for note in notes:
        print(f"note: {note}")
    for problem in problems:
        print(f"error: {problem}", file=sys.stderr)
    if problems:
        return 1
    if args.update_docs:
        replace_generated(DOC, {"summary": summary(rows)})
        with DOC_CSV.open("w", newline="") as file:
            writer = csv.DictWriter(file, rows[0].keys(), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    return 0


if __name__ == "__main__":
    sys.exit(main())
