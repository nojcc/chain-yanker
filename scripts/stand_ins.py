#!/usr/bin/env python3
"""Check the stand-ins for the PS2 library functions the game calls.

Every function that docs/platform-calls.csv marks as needed must be defined
exactly once, in chain-yanker/bindings or in what the port builds from the
decompilation (the files in chain-yanker/decomp-sources.txt, and the functions in
decomp-functions.txt and decomp-library-functions.txt), and declared in one of the bindings' headers.
Only the headers that nothing but translated code includes leave a declaration to the decompilation's
header, which they include.

- If a header in the decompilation declares the function, the stand-in must have
  the same signature.
- Otherwise the stand-in must be marked PS2_UNCONFIRMED. If the decompilation's
  source files define or declare the function, its signature must agree with one
  of them, except for the values that docs/pointers.csv lists. Those can be a
  pointer where the source has an int, or the reverse: on the PS2, both are 4
  bytes.
- docs/pointers.csv must list every pointer in an unconfirmed signature, with its
  evidence and how certain it is. What the game passes for one is an address in the
  PS2's memory, which scripts/translate.py turns into a pointer.

Exits with status 1 if anything is wrong.

usage: stand_ins.py [--update-docs] [--table FILE]

--table only writes the list in docs/stand-ins.csv as C++ initializers for
Ps2Host::Function.
"""

import argparse
import collections
import csv
import json
import re
import sys
from pathlib import Path

import decomp_functions
from compile_report import ROOT, replace_generated

DECOMP = ROOT / "god-hand-decomp"
BINDINGS = ROOT / "chain-yanker" / "bindings"
CALLS = ROOT / "docs" / "platform-calls.csv"
DOC = ROOT / "docs" / "stand-ins.md"
DOC_CSV = ROOT / "docs" / "stand-ins.csv"
POINTERS = ROOT / "docs" / "pointers.csv"
DECOMP_SOURCES = ROOT / "chain-yanker" / "decomp-sources.txt"

# Functions in the bindings that the game doesn't call itself.
HELPERS = {"ADXT_Destroy", "ADXT_SetOutVol", "ADXT_SetReloadTime", "ADXT_Stop", "Adx_Decode",
           "Adx_MakeKey", "Adx_ReadHeader", "Adx_Start", "Cri_FindPartitionFile",
           "Draw_BendingMesh", "Draw_FindPicture", "Draw_FindTexture", "Draw_FreeMeshes", "Draw_FreeTextures",
           "Draw_Mesh", "Draw_OnPicture", "Draw_PrepareMesh", "Draw_Shape", "Draw_ShowPicture", "Draw_StartPicture",
           "GuardedCall_00329FD0_329F98", "Ps2_Log", "Ps2_LogError", "Ps2_LogLeftOut",
           "Ps2_LogWarning", "Ps2_RecordCall", "Ps2_Start", "Ps2_StopFor", "Ps2_StopThreads",
           "Ps2_ThreadCount", "Ps2_VblankCount", "SdeRpcClientInit", "Sofdec_ReadPacket",
           "SoundDriver_CloseTable", "SoundDriver_OpenTable", "SoundDriver_Reset",
           "SoundDriver_Run", "SoundDriver_SetBank", "SoundDriver_WriteSamples",
           "SoundDriver_WriteTable", "func_00329438", "func_003297A8", "func_0032B188",
           "func_0032B300", "func_0032BB48", "func_003758E8", "func_003781F8",
           "func_00378398", "sceVu0TransMatrix"}
KINDS = {"pointer", "IOP address", "integer"}
CONFIDENCE = {"certain", "likely", "unsettled"}

BASE_TYPES = {"void", "char", "short", "int", "long", "float", "double", "signed", "unsigned"}
# long is 8 bytes on the PS2, but only 4 on 64-bit Windows, so stand-ins use long long.
SAME_TYPE = {
    "unsigned": "unsigned int", "u_int": "unsigned int", "u_long": "unsigned long long", "Sint32": "int",
    # Microsoft's compiler has no type of 128 bits, so a pointer to one is only a pointer.
    "u_long128 *": "void *",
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


def agrees(signature, known, traced=()):
    """Whether an unconfirmed signature agrees with what the source files say.
    traced holds the values, "result" or a parameter's number, that may differ."""

    def matches(value, ours, theirs):
        if ours == theirs or is_pointer(ours) and is_pointer(theirs):
            return True
        return value in traced and all(is_pointer(t) or t in ("int", "unsigned int") for t in (ours, theirs))

    # Source files that ignore a result often declare the function as void.
    return any(matches("result", signature.result, k.result) for k in known) and any(
        len(k.params) == len(signature.params)
        and all(matches(str(i), ours, theirs) for i, (ours, theirs) in enumerate(zip(signature.params, k.params), 1))
        for k in known)


def check_pointers(name, signature, traced):
    """Problems with what docs/pointers.csv says about one unconfirmed signature."""
    problems = []
    values = {"result": signature.result, **{str(i): p for i, p in enumerate(signature.params, 1)}}
    for value, type_text in values.items():
        row = traced.get(value)
        if row is None:
            if is_pointer(type_text):
                problems.append(f"{name}: {POINTERS.name} doesn't list its pointer ({value})")
        elif is_pointer(type_text) == (row["kind"] == "integer"):
            problems.append(f"{name}: {POINTERS.name} says {value} is of kind {row['kind']}, but it's {type_text}")
    for value, row in traced.items():
        if value not in values:
            problems.append(f"{name}: {POINTERS.name} lists {value}, which it doesn't have")
        if row["kind"] not in KINDS or row["confidence"] not in CONFIDENCE:
            problems.append(f"{name}: {POINTERS.name} has an unknown kind or confidence for {value}")
        if not row["evidence"]:
            problems.append(f"{name}: {POINTERS.name} has no evidence for {value}")
    return problems


def check_function(name, standin, in_headers, in_sources, traced):
    """Problems with one stand-in, and where its signature comes from."""
    if in_headers:
        if standin.signature not in in_headers:
            return [f"{name}: its signature differs from the decompilation's header"], "header"
        return [], "header"
    origin = "source" if in_sources else "none"
    problems = []
    if not standin.unconfirmed:
        problems.append(f"{name}: no header in the decompilation declares it, so it needs PS2_UNCONFIRMED")
    if in_sources and not agrees(standin.signature, in_sources, traced):
        problems.append(f"{name}: its signature differs from the decompilation's source files")
    problems += check_pointers(name, standin.signature, traced)
    return problems, origin


def check(needed, symbols, headers, sources, decomp_headers, decomp_sources, pointers=(), built=()):
    """Compare the stand-ins with the list. built holds the text of the
    decompilation's files that the port builds. Returns the problems, notes and
    rows."""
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

    # A function that only records its calls does nothing yet.
    only_recorded = {name for text in sources for name in re.findall(r"\bSTAND_IN\((\w+)", text)}
    built_names = {d.name for text in built for d in declarations(text) if d.is_definition}
    traced = collections.defaultdict(dict)
    for row in pointers:
        traced[row["name"]][row["value"]] = row

    for row in needed:
        name, symbol = row["name"], symbols.get(row["address"], row["name"])
        from_decomp = bool(built_names & {name, symbol})
        names = {name, symbol, aliases.get(name, name)}
        theirs = [d for n in sorted(names) for d in decomp_headers.get(n, [])]
        in_headers = [d.signature for d in theirs]
        if not declared[name]:
            declared[name] = theirs[:1]
        for count, what in ((len(declared[name]), "declarations"), (defined[name] + from_decomp, "definitions")):
            if count != 1:
                problems.append(f"{name}: expected 1, found {count} {what}")
        if len(declared[name]) != 1:
            continue
        in_sources = [d.signature for n in sorted(names) for d in decomp_sources.get(n, [])]
        standin = declared[name][0]
        found, origin = check_function(name, standin, in_headers, in_sources, traced.pop(name, {}))
        problems += found
        if in_headers and standin.unconfirmed:
            notes.append(f"{name}: a header in the decompilation now declares it, so PS2_UNCONFIRMED can go")
        if symbol != aliases.get(name, name):
            notes.append(f"{name}: the decompilation now calls it {symbol}")
        rows.append({"group": row["group"], "address": row["address"], "name": name,
                     "signature": standin.text, "confirmed": "yes" if origin == "header" else "no",
                     "declared_in": {"header": "header", "source": "source files", "none": "nowhere"}[origin],
                     "code": "decompilation" if from_decomp else "port",
                     "works": "no" if name in only_recorded else "yes"})

    for name in sorted(traced):
        problems.append(f"{name}: {POINTERS.name} lists it, but isn't about a function the port needs")

    for name in sorted((set(declared) | set(defined)) - {r["name"] for r in needed} - HELPERS):
        problems.append(f"{name}: has a stand-in, but isn't a function the port needs")
    return problems, notes, rows


def find_declarations(paths, wanted):
    found = collections.defaultdict(list)
    for path in paths:
        text = path.read_text(errors="replace")
        if wanted.isdisjoint(re.findall(r"\w+", text)):
            continue
        for d in declarations(text):
            if d.name in wanted:
                found[d.name].append(d)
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


def pointer_summary(pointers):
    """The values whose type differs from the decompilation's, then the unsettled ones."""

    def table(rows):
        lines = ["| Function | Value | Is | Confidence | Evidence |", "|---|---|---|---|---|"]
        for r in rows:
            value = f"parameter {r['value']}" if r["value"].isdigit() else r["value"]
            evidence = r["evidence"][0].upper() + r["evidence"][1:]
            lines.append(f"| `{r['name']}` | {value} | {r['kind']} | {r['confidence']} | {evidence} |")
        return "\n".join(lines)

    settled = [r for r in pointers if r["changed"] == "yes" and r["confidence"] != "unsettled"]
    return table(settled), table([r for r in pointers if r["confidence"] == "unsettled"])


def write_table(path):
    with DOC_CSV.open(newline="") as file:
        # A function in a module has no fixed address.
        lines = [f'{{{r["address"] if r["address"].startswith("0x") else 0}, "{r["name"]}", "{r["group"]}", '
                 + (f'"{r["code"]}"' if r["works"] == "yes" else "nullptr") + "},\n" for r in csv.DictReader(file)]
    path.write_text("".join(lines))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--update-docs", action="store_true", help="refresh the tables in docs/")
    parser.add_argument("--table", type=Path, metavar="FILE", help="write the list for the build")
    args = parser.parse_args()
    if args.table:
        write_table(args.table)
        return 0

    with CALLS.open(newline="") as file:
        needed = [row for row in csv.DictReader(file) if row["status"] == "needed"]
    views = json.loads((DECOMP / "progress" / "code_views.json").read_text())
    symbols = {f"0x{address:08X}": name for address, name in zip(views["addr"], views["name"])}
    wanted = {row["name"] for row in needed} | {symbols[r["address"]] for r in needed if r["address"] in symbols}
    with POINTERS.open(newline="") as file:
        pointers = list(csv.DictReader(file))
    built = [line for line in DECOMP_SOURCES.read_text().splitlines() if line and not line.startswith("#")]
    copied = [item for path in (decomp_functions.FUNCTIONS, decomp_functions.LIBRARY_FUNCTIONS)
              for item in decomp_functions.read_list(path.read_text()).items()]
    source_paths = [p for p in sorted((DECOMP / "src").rglob("*")) if p.suffix in (".c", ".cc")]
    problems, notes, rows = check(
        needed, symbols,
        [p.read_text() for p in sorted((BINDINGS / "include").rglob("*.h"))],
        [p.read_text() for p in sorted(BINDINGS.glob("*.c*"))],
        find_declarations(sorted((DECOMP / "include").rglob("*.h")), wanted), find_declarations(source_paths, wanted),
        pointers,
        [(DECOMP / "src" / path).read_text(errors="replace") for path in built]
        + [decomp_functions.select((DECOMP / "src" / path).read_text(errors="replace"), functions)
           for path, functions in copied])

    print(summary(rows))
    for note in notes:
        print(f"note: {note}")
    for problem in problems:
        print(f"error: {problem}", file=sys.stderr)
    if problems:
        return 1
    if args.update_docs:
        changed, unsettled = pointer_summary(pointers)
        replace_generated(DOC, {"summary": summary(rows), "changed": changed, "unsettled": unsettled})
        with DOC_CSV.open("w", newline="") as file:
            writer = csv.DictWriter(file, rows[0].keys(), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        return 0
    with DOC_CSV.open(newline="") as file:
        if list(csv.DictReader(file)) != rows:
            print(f"error: {DOC_CSV.name} is out of date. Run stand_ins.py --update-docs", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
