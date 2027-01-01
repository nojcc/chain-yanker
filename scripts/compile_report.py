#!/usr/bin/env python3
"""Measure how much of the decompilation's matched C and C++ compiles for the
port.

A function counts as matched when progress/report.json in the decompilation
gives it a 100% match and its unit is a C or C++ file. Every such file is
compiled to an object file on its own. If the file compiles, all of its matched
functions count as compiled. If it doesn't, none of them do.

The port gives pointers 4 bytes, like the PS2. The files are compiled for a target
that does too, the one for which scripts/translate.py reads them. That's done with
copies in the build directory, which have the same changes as the ones that the
port builds (see transform), and the same edits to headers. The decompilation itself is never modified. Its
checks of struct sizes and offsets stay in, so a file where one fails doesn't
compile.

The headers in chain-yanker/ps2/include/replacements take the place of the
decompilation's headers with the same names. Files that include one of them are
also compiled with the decompilation's own, to show what the replacements add.
Functions that chain-yanker/excluded.json lists aren't counted at all.
"""

import argparse
import collections
import concurrent.futures
import csv
import functools
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from translate import TARGET

ROOT = Path(__file__).resolve().parent.parent
PORT_INCLUDE = ROOT / "chain-yanker" / "ps2" / "include"
EXCLUDED_FILE = ROOT / "chain-yanker" / "excluded.json"
FIXES = ROOT / "chain-yanker" / "decomp-fixes.json"
PORT_FLAGS = ("-Iport/replacements", "-Iport")
SOURCE_SUFFIXES = (".c", ".cc", ".cpp")
HEADER_SUFFIXES = (".h", ".hpp", ".inc")

SECTION_RE = re.compile(r"__attribute__\s*\(\(\s*section\s*\([^()]*\)\s*\)\)")
LONG_RE = re.compile(r"\blong\s+long\b|\blong\b(?!\s+double\b)")
# A number with 64 bits on the PS2, such as 1UL.
LONG_NUMBER_RE = re.compile(r"(?<![\w.])(0[xX][\da-fA-F]+|\d+)([uU]?)[lL]([uU]?)(?![\w.])")
DIAG_RE = re.compile(r"^(?P<file>[^\s:][^:]*):(?P<line>\d+):\d+: (?P<kind>error|warning): (?P<text>.*)$")

# A macro without a replacement looks like a call to an undeclared function.
MISSING_MACRO_RE = re.compile(r"implicit declaration of function '(VU0|FPU|ps2)_")
INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.M)
DEFINE_RE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)\(", re.M)

# What the original compiler let pass, and the port's build does too. 4-byte pointers make it harmless.
PERMISSIVE = ("-Wno-int-conversion", "-Wno-incompatible-function-pointer-types", "-Wno-return-mismatch",
              "-Wno-error=implicit-function-declaration")

GROUPS = {
    "dialect": "Old GCC 2.95/SN dialect (C and C++)",
    "mips": "MIPS-only code",
    "size": "Assumptions about the size of types",
    "headers": "PS2 SDK and middleware headers",
    "other": "Anything else",
}
CAUSES = {
    "mips-vu0": ("mips", "Inline assembly: VU0 macro mode"),
    "mips-fpu": ("mips", "Inline assembly: FPU instructions and `f` constraints"),
    "mips-mmi": ("mips", "Inline assembly: MMI (128-bit integer)"),
    "mips-syscall": ("mips", "Inline assembly: EE kernel system calls"),
    "mips-asm": ("mips", "Inline assembly: other MIPS instructions and registers"),
    "int128": ("mips", "128-bit vector types"),
    "layout": ("size", "Structs with another layout than the original's"),
    "long-overload": ("size", "Functions for both `long` and `long long`, which are the same type in the port"),
    "size-type": ("size", "`size_t` assumed to be `unsigned int`"),
    "builtin": ("dialect", "Compiler built-ins that no longer exist"),
    "redeclared": ("dialect", "Conflicting declarations of the same name"),
    "incomplete-array": ("dialect", "Arrays of a struct that isn't defined yet"),
    "typedef-keyword": ("dialect", "Type names redefined through macros"),
    "missing-header": ("headers", "Header not found"),
    "other": ("other", "Not classified"),
}

VU0_INSN = re.compile(r"^(?:[lsq]\w*c2|c[ft]c2|v[a-z]+)\b")
MMI_INSN = re.compile(r"^(?:p[a-z]{3,}\w*|[ls]q|mfsa|mtsa\w*|qfsrv)\b")
FPU_INSN = re.compile(r"^(?:\w+\.s|\w+\.w|\w+\.s\.w|cvt\.\w\.\w|[ls]wc1|m[ft]c1|c[ft]c1|bc1\w+)\b")


def classify_asm(block):
    """Name the cause for an assembler or asm constraint error from its context."""
    if re.search(r"\bEE_SYSCALL\w*|\bsyscall\b", block):
        return "mips-syscall"
    kinds = collections.Counter()
    for line in block.splitlines():
        text = line.split("|", 1)[-1]
        for part in re.split(r"\\n|[\"\t;]", text):
            part = part.strip()
            if VU0_INSN.match(part):
                kinds["mips-vu0"] += 1
            elif MMI_INSN.match(part):
                kinds["mips-mmi"] += 1
            elif FPU_INSN.match(part):
                kinds["mips-fpu"] += 1
    for cause in ("mips-vu0", "mips-mmi", "mips-fpu"):
        if kinds[cause]:
            return cause
    if re.search(r"\bVU0_|\bCVEC_", block):
        return "mips-vu0"
    if re.search(r"constraint '=?&?f'|\bFPU_", block):
        return "mips-fpu"
    return "mips-asm"


def classify(text, block):
    if "file not found" in text:
        return "missing-header"
    missing = MISSING_MACRO_RE.search(text)
    if missing:
        return "mips-fpu" if missing[1] == "FPU" else "mips-vu0"
    if "<inline asm>" in block or " in asm" in text:
        return classify_asm(block)
    if "__int128" in text or "vector" in text:
        return "int128"
    if "array is too large" in text or "negative size" in text:
        return "layout"
    if "class member cannot be redeclared" in text:
        return "long-overload"
    if "takes type size_t" in text or "non-allocating placement new" in text:
        return "size-type"
    if "__builtin_" in text or "va_list" in text or re.search(r"\bva_start\b", block):
        return "builtin"
    if "incomplete element type" in text:
        return "incomplete-array"
    if "cannot combine with previous" in text:
        return "typedef-keyword"
    if re.search(r"conflicting types|redeclaration of|redefinition of", text):
        return "redeclared"
    return "other"


def parse_diagnostics(stderr):
    """Return (kind, file, line, text, block) for each diagnostic. The block is
    the diagnostic with its source excerpt and notes."""
    diagnostics = []
    for line in stderr.splitlines():
        match = DIAG_RE.match(line)
        if match:
            diagnostics.append([match["kind"], match["file"], int(match["line"]), match["text"], [line]])
        elif diagnostics:
            diagnostics[-1][4].append(line)
    return [(k, f, n, t, "\n".join(b)) for k, f, n, t, b in diagnostics]


def find_errors(diagnostics):
    """Return the errors, counting an unknown compiler built-in and a macro
    without a replacement as errors. In C89 clang only warns and calls a function
    that doesn't exist."""
    return [d for d in diagnostics if d[0] == "error" or "use of unknown builtin" in d[3]
            or MISSING_MACRO_RE.search(d[3])]


def blank(match):
    """Remove a match but keep its line breaks, so line numbers stay right."""
    return "\n" * match[0].count("\n")


def transform(text):
    """The decompilation's text as the port builds it. macOS rejects the names of the
    sections that place each function for the original linker script, and the PS2's
    long has 64 bits."""
    return LONG_NUMBER_RE.sub(r"\1\2\3LL", LONG_RE.sub("long long", SECTION_RE.sub(blank, text)))


def read_fixes():
    """The edits to the decompilation's files that the port builds with, by file."""
    fixes = collections.defaultdict(list)
    for edit in json.loads(FIXES.read_text(encoding="utf-8"))["fixes"]:
        fixes[edit["file"]].append(edit)
    return dict(fixes)


def fix(copies, edits):
    """Edit the copies of a file: the game's, the libraries', or both."""
    copies = list(copies)
    for edit in edits:
        counts = [text.count(edit["from"]) for text in copies]
        if sorted(set(counts)) not in ([1], [0, 1]):
            raise ValueError(f"a fix should apply once, but its text is there {max(counts)} times: {edit['from']}")
        copies = [text.replace(edit["from"], edit["to"]) for text in copies]
    return copies


def write_copies(decomp, work):
    fixes = read_fixes()  # only those of the headers
    for folder in ("src", "include", "port"):
        shutil.rmtree(work / folder, ignore_errors=True)
    shutil.copytree(PORT_INCLUDE, work / "port")
    for top in ("src", "include"):
        for path in sorted((decomp / top).rglob("*")):
            if path.suffix in SOURCE_SUFFIXES + HEADER_SUFFIXES:
                out = work / path.relative_to(decomp)
                out.parent.mkdir(parents=True, exist_ok=True)
                text = path.read_text(encoding="utf-8", errors="surrogateescape")
                [text] = fix([text], fixes.get(path.relative_to(decomp).as_posix(), []))
                out.write_text(transform(text), encoding="utf-8", errors="surrogateescape", newline="")


def port_headers():
    """The replacement headers, by the name game code includes them with."""
    folder = PORT_INCLUDE / "replacements"
    return {path.relative_to(folder).as_posix(): path for path in sorted(folder.rglob("*.h"))}


def files_that_include(decomp, wanted):
    """Return the source files that include one of the headers, also through
    other headers."""
    @functools.lru_cache(maxsize=None)
    def included(path):
        return frozenset(INCLUDE_RE.findall(path.read_text(encoding="utf-8", errors="replace")))

    reaches = set(wanted)
    headers = {p.relative_to(decomp / "include").as_posix(): p for p in (decomp / "include").rglob("*.h")}
    while True:
        more = {name for name, path in headers.items() if name not in reaches and included(path) & reaches}
        if not more:
            break
        reaches |= more
    return {p.relative_to(decomp).as_posix() for p in (decomp / "src").rglob("*")
            if p.suffix in SOURCE_SUFFIXES and included(p) & reaches}


def missing_macros(decomp):
    """Macros in a replaced header that the replacement doesn't have."""
    missing = []
    for name, path in port_headers().items():
        original = decomp / "include" / name
        # A replacement that includes the original keeps its macros.
        if original.is_file() and "#include_next" not in path.read_text(encoding="utf-8"):
            ours = set(DEFINE_RE.findall(path.read_text(encoding="utf-8")))
            missing += [m for m in DEFINE_RE.findall(original.read_text(encoding="utf-8", errors="replace"))
                        if m not in ours]
    return sorted(missing)


def excluded_ranges():
    """Return (start, end, name) for each range of code the port leaves out."""
    listed = json.loads(EXCLUDED_FILE.read_text(encoding="utf-8"))["excluded"]
    return [(int(a, 16), int(b, 16), part["name"]) for part in listed for a, b in part["ranges"]]


def find_clang(name):
    """Resolve the compiler. On macOS this skips the slow /usr/bin launcher."""
    if name == "clang" and sys.platform == "darwin":
        found = subprocess.run(["xcrun", "-f", "clang"], capture_output=True, text=True)
        if found.returncode == 0:
            return found.stdout.strip()
    path = shutil.which(name)
    if not path:
        raise SystemExit(f"error: compiler not found: {name}")
    return path


@functools.lru_cache(maxsize=None)
def frontend_command(clang, cxx, extra):
    """Ask the clang driver for the compiler command it would run. Running that
    command directly for each file halves the time a file takes."""
    placeholder = "input.cc" if cxx else "input.c"
    command = [
        clang, "-###", *TARGET, "-x", "c++" if cxx else "c",
        "-std=gnu++98" if cxx else "-std=gnu89", "-O0", "-DGODHAND_PORT", *PERMISSIVE,
        *extra, "-Iinclude", "-Iinclude/sce", "-ferror-limit=0", "-fno-color-diagnostics",
        "-c", "-o", os.devnull, placeholder,
    ]
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / placeholder).touch()
        done = subprocess.run(command, cwd=folder, capture_output=True, text=True, check=True)
    jobs = [line for line in done.stderr.splitlines() if '"-cc1"' in line]
    if len(jobs) != 1:
        raise SystemExit(f"error: expected one compiler command from {clang}, got:\n{done.stderr}")
    arguments = shlex.split(jobs[0])
    for flag in ("-fdebug-compilation-dir", "-fcoverage-compilation-dir"):
        arguments = [a for a in arguments if not a.startswith(flag + "=")]
    if arguments[-1] != placeholder:
        raise SystemExit(f"error: unexpected compiler command from {clang}: {jobs[0]}")
    return arguments[:-1]


def compile_file(clang, work, source, extra):
    """Compile a file, and return its diagnostics and the errors among them."""
    command = frontend_command(clang, not source.endswith(".c"), extra)
    done = subprocess.run([*command, source], cwd=work, capture_output=True, text=True, errors="replace")
    diagnostics = parse_diagnostics(done.stderr)
    errors = find_errors(diagnostics)
    if done.returncode != 0 and not errors:
        raise RuntimeError(f"{source}: the compiler failed without an error:\n{done.stderr[-2000:]}")
    return diagnostics, errors


def measure_file(clang, work, replaced, unit):
    source = unit["file"]
    diagnostics, errors = compile_file(clang, work, source, PORT_FLAGS)
    without = compile_file(clang, work, source, ())[1] if source in replaced else errors
    causes = {}
    for _, file, line, text, block in errors:
        causes.setdefault(classify(text, block), f"{file}:{line}: {text}")
    return {**unit, "compiled": not errors, "compiled_without_replacements": not without,
            "causes": dict(sorted(causes.items())),
            "undeclared_calls": sum("implicit declaration of function" in d[3] or
                                    "implicitly declaring library function" in d[3] for d in diagnostics)}


def load_units(decomp):
    """Return the matched C and C++ units, the matched code in other units, and
    the matched code that the port leaves out."""
    report = json.loads((decomp / "progress" / "report.json").read_text(encoding="utf-8"))
    views = json.loads((decomp / "progress" / "code_views.json").read_text(encoding="utf-8"))
    addresses = dict(zip(views["name"], views["addr"]))
    ranges = excluded_ranges()
    units, excluded, left_out = [], [0, 0], [0, 0]

    def is_left_out(function):
        address = addresses.get(function["name"], -1)
        return any(start <= address < end for start, end, _ in ranges)

    for unit in report["units"]:
        functions = [f for f in unit.get("functions", []) if f.get("fuzzy_match_percent") == 100.0]
        matched = [int(f["size"]) for f in functions if not is_left_out(f)]
        left_out[0] += len(functions) - len(matched)
        left_out[1] += sum(int(f["size"]) for f in functions) - sum(matched)
        if not matched:
            continue
        source = next((unit["name"] + s for s in SOURCE_SUFFIXES if (decomp / (unit["name"] + s)).is_file()), None)
        if source:
            units.append({"file": source, "functions": len(matched), "bytes": sum(matched)})
        else:
            excluded[0] += len(matched)
            excluded[1] += sum(matched)
    if not units:
        raise SystemExit("error: no matched C or C++ units found in progress/report.json")
    measures = report["measures"]
    found = (sum(u["functions"] for u in units) + excluded[0] + left_out[0],
             sum(u["bytes"] for u in units) + excluded[1] + left_out[1])
    if found != (int(measures["matched_functions"]), int(measures["matched_code"])):
        raise SystemExit(f"error: unit totals {found} disagree with the totals in progress/report.json")
    return (units, {"functions": excluded[0], "bytes": excluded[1]},
            {"functions": left_out[0], "bytes": left_out[1]})


def decomp_commit(decomp):
    done = subprocess.run(["git", "-C", str(decomp), "rev-parse", "HEAD"], capture_output=True, text=True)
    return done.stdout.strip() if done.returncode == 0 else "unknown"


def measure(args):
    clang = find_clang(args.cc)
    version = subprocess.run([clang, "--version"], capture_output=True, text=True, check=True).stdout.splitlines()[0]
    commit = decomp_commit(args.decomp)
    results = args.build_dir / "results.json"
    inputs = [Path(__file__), EXCLUDED_FILE, FIXES, *sorted(PORT_INCLUDE.rglob("*.h"))]
    key = hashlib.sha256("\0".join([
        *(path.read_text(encoding="utf-8") for path in inputs), *TARGET, commit, version]).encode()).hexdigest()
    if args.reuse and commit != "unknown" and results.is_file():
        data = json.loads(results.read_text(encoding="utf-8"))
        if data.get("key") == key:
            print("Reusing the saved results for this decompilation commit and compiler.")
            return data

    units, excluded, left_out = load_units(args.decomp)
    replaced = files_that_include(args.decomp, port_headers())
    args.build_dir.mkdir(parents=True, exist_ok=True)
    write_copies(args.decomp, args.build_dir)
    with concurrent.futures.ProcessPoolExecutor(args.jobs) as pool:
        measure_one = functools.partial(measure_file, clang, args.build_dir, replaced)
        files = list(pool.map(measure_one, units, chunksize=16))
    data = {"key": key, "commit": commit, "compiler": version, "target": TARGET[1],
            "excluded": excluded, "left_out": left_out, "missing_macros": missing_macros(args.decomp), "files": files}
    results.write_text(json.dumps(data), encoding="utf-8")
    return data


def total(files):
    files = list(files)
    return {"files": len(files), "functions": sum(f["functions"] for f in files),
            "bytes": sum(f["bytes"] for f in files)}


def row(label, part, whole):
    cells = [label]
    for unit in ("bytes", "functions", "files"):
        cells.append(f"{part[unit]:,} / {whole[unit]:,} ({100 * part[unit] / max(whole[unit], 1):.2f}%)")
    return "| " + " | ".join(cells) + " |"


def headline_markdown(data):
    files = data["files"]
    whole, good = total(files), [f for f in files if f["compiled"]]
    names = ", ".join(f"`{name}`" for name in port_headers())
    left_out, missing = data["left_out"], data["missing_macros"]
    notes = [f"Left out of the port, and of these numbers: {left_out['functions']:,} matched functions "
             f"({left_out['bytes']:,} bytes) of the {', '.join(sorted({r[2] for r in excluded_ranges()}))}.", ""]
    if missing:
        notes += ["Macros without a replacement: " + ", ".join(f"`{m}`" for m in missing) + ".", ""]
    return "\n".join([
        "Matched C and C++ that compiles with 4-byte pointers:", "",
        "| | Bytes | Functions | Files |", "|---|---:|---:|---:|",
        row("**Compiles**", total(good), whole),
        row("- of which C++, which the port can't build yet",
            total(f for f in good if not f["file"].endswith(".c")), whole),
        row("- of which calls a function that isn't declared", total(f for f in good if f["undeclared_calls"]), whole),
        row(f"With the decompilation's own {names}", total(f for f in files if f["compiled_without_replacements"]),
            whole), "",
        *notes,
        f"Decompilation commit `{data['commit'][:12]}`, {data['compiler']}, target `{data['target']}`.", ""])


def causes_markdown(data):
    failing = [f for f in data["files"] if not f["compiled"]]
    whole = total(failing)
    lines = [f"{whole['files']:,} files don't compile. They hold {whole['functions']:,} matched functions "
             f"({whole['bytes']:,} bytes). A file can have more than one cause, so the rows add up to more "
             "than the total. \"Only cause\" counts the files where nothing else was found.", "",
             "| Cause | Files | Functions | Bytes | Only cause: files | Only cause: bytes |",
             "|---|---:|---:|---:|---:|---:|"]

    def add(label, inside):
        hit = total(f for f in failing if set(f["causes"]) & inside)
        only = total(f for f in failing if set(f["causes"]) <= inside)
        lines.append(f"| {label} | {hit['files']:,} | {hit['functions']:,} | {hit['bytes']:,} "
                     f"| {only['files']:,} | {only['bytes']:,} |")

    for group, title in GROUPS.items():
        add(f"**{title}**", {c for c, (g, _) in CAUSES.items() if g == group})
        for cause, (owner, label) in CAUSES.items():
            if owner == group and group not in ("other", "headers"):
                add(label, {cause})
    lines.append("")
    return "\n".join(lines)


def examples_markdown(data, count=3):
    lines = []
    for cause, (_, label) in CAUSES.items():
        shown, seen = [], set()
        for f in data["files"]:
            message = f.get("causes", {}).get(cause)
            if not message:
                continue
            kind = re.sub(r"'[^']*'|\d+", "", message.split(": ", 1)[1])
            if kind not in seen:
                seen.add(kind)
                shown.append(message)
            if len(shown) == count:
                break
        if shown:
            lines += [f"{label}:", ""] + ["- `" + m.replace("`", "'") + "`" for m in shown] + [""]
    return "\n".join(lines)


def replace_generated(path, sections):
    """Refresh the generated blocks of a hand-written Markdown file."""
    text = path.read_text(encoding="utf-8")
    for name, body in sections.items():
        pattern = re.compile(rf"(<!-- begin {name} -->\n).*?(<!-- end {name} -->)", re.S)
        if not pattern.search(text):
            raise SystemExit(f"error: {path} has no '{name}' block")
        text = pattern.sub(lambda m: m[1] + body.rstrip("\n") + "\n" + m[2], text)
    path.write_text(text, encoding="utf-8")


def write_failures(path, data):
    with open(path, "w", encoding="utf-8", newline="") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["file", "functions", "bytes", "causes"])
        for f in sorted(data["files"], key=lambda f: f["file"]):
            if not f["compiled"]:
                writer.writerow([f["file"], f["functions"], f["bytes"], " ".join(f["causes"])])


def main():
    parser = argparse.ArgumentParser(description="Measure how much matched code compiles for the port.")
    parser.add_argument("--decomp", type=Path, default=ROOT / "god-hand-decomp", help="decompilation checkout")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "compile-report", help="working directory")
    parser.add_argument("--cc", default="clang", help="clang to use")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    parser.add_argument("--reuse", action="store_true", help="reuse saved results if nothing changed")
    parser.add_argument("--summary", type=Path, help="append the result to this Markdown file")
    parser.add_argument("--update-docs", action="store_true", help="refresh the report in docs/")
    args = parser.parse_args()
    args.decomp = args.decomp.resolve()
    args.build_dir = args.build_dir.resolve()
    if not (args.decomp / "progress" / "report.json").is_file():
        raise SystemExit(f"error: no decompilation at {args.decomp}. Run: git submodule update --init")

    data = measure(args)
    headline, causes = headline_markdown(data), causes_markdown(data)
    print(headline)
    print(causes)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write("## Matched code that compiles\n\n" + headline + "\n### Why the rest fails\n\n" + causes)
    if args.update_docs:
        docs = ROOT / "docs"
        replace_generated(docs / "compile-report.md",
                          {"result": headline, "causes": causes, "examples": examples_markdown(data)})
        write_failures(docs / "compile-failures.csv", data)


if __name__ == "__main__":
    main()
