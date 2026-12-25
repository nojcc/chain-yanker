#!/usr/bin/env python3
"""Measure how much of the decompilation's matched C and C++ compiles for a
64-bit ARM Mac.

A function counts as matched when progress/report.json in the decompilation
gives it a 100% match and its unit is a C or C++ file. Every such file is
compiled to an object file on its own. If the file compiles, all of its matched
functions count as compiled. If it doesn't, none of them do.

Each file is compiled three times, from edited copies of the sources written to
the build directory. The decompilation itself is never modified.

  native   The real measurement. Two things that only serve the matching build
           are removed: the section attributes that place each function for the
           original linker script (Mach-O rejects their names), and the struct
           size and offset checks (`typedef char x[cond ? 1 : -1];`). Padding
           after a struct that outgrew it is cut to 1 byte. The port's build
           does the same to the files it takes from the decompilation.
  checked  Same target with the checks left in, to see which of them fail.
  ilp32    Checks left in, 4-byte pointers and 8-byte `long`, like the PS2's
           compiler. It gives the original struct layouts to compare with, and
           shows errors that the 64-bit errors hide.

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

ROOT = Path(__file__).resolve().parent.parent
TARGET = "arm64-apple-macos13.0"
ILP32_TARGET = "arm64_32-apple-watchos9.0"
PORT_INCLUDE = ROOT / "chain-yanker" / "ps2" / "include"
EXCLUDED_FILE = ROOT / "chain-yanker" / "excluded.json"
PORT_FLAGS = ("-Iport/replacements", "-Iport")
SOURCE_SUFFIXES = (".c", ".cc", ".cpp")
HEADER_SUFFIXES = (".h", ".hpp", ".inc")

SECTION_RE = re.compile(r"__attribute__\s*\(\(\s*section\s*\([^()]*\)\s*\)\)")
CHECK_RE = re.compile(r"typedef\s+char\s+\w+\s*\[[^;{}]*\?\s*1\s*:\s*-\s*1\s*\)?\s*\]\s*;")
# Padding from a struct to the next field, such as [0x50 - sizeof(cIDBaseObj)].
PADDING_RE = re.compile(r"\[([^][;]*-\s*sizeof\s*\([^()]*\)(?:\s*\*\s*\w+)?)\s*\]")
LONG_RE = re.compile(r"\blong\s+long\b|\blong\b(?!\s+double\b)")
DIAG_RE = re.compile(r"^(?P<file>[^\s:][^:]*):(?P<line>\d+):\d+: (?P<kind>error|warning): (?P<text>.*)$")
LAYOUT_RE = re.compile(r"^Type: (.*)\n\nLayout: (<ASTRecordLayout\n(?:.+\n)*)", re.M)

# Replacing `long` with `long long` can turn two overloads or typedefs into one.
LONG_SIDE_EFFECT_RE = re.compile(r"class member cannot be redeclared|previous 'long long' declaration")

# A macro without a replacement looks like a call to an undeclared function.
MISSING_MACRO_RE = re.compile(r"implicit declaration of function '(VU0|FPU|ps2)_")
INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.M)
DEFINE_RE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)\(", re.M)

# Errors that are only errors by default, and that 4-byte pointers make harmless.
PERMISSIVE = ["-Wno-int-conversion", "-Wno-incompatible-function-pointer-types", "-Wno-return-mismatch"]
TRUNCATION_FLAGS = ("-Wpointer-to-int-cast", "-Wvoid-pointer-to-int-cast",
                    "-Wint-to-pointer-cast", "-Wint-to-void-pointer-cast")

GROUPS = {
    "dialect": "Old GCC 2.95/SN dialect (C and C++)",
    "mips": "MIPS-only code",
    "pointer": "32-bit assumptions",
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
    "pointer-padding": ("pointer", "Struct padding that goes negative when pointers grow"),
    "pointer-cast": ("pointer", "Pointers and integers converted into each other"),
    "size-type": ("pointer", "`size_t` assumed to be `unsigned int`"),
    "builtin": ("dialect", "Compiler built-ins that no longer exist"),
    "redeclared": ("dialect", "Conflicting declarations of the same name"),
    "incomplete-array": ("dialect", "Arrays of a struct that isn't defined yet"),
    "typedef-keyword": ("dialect", "Type names redefined through macros"),
    "loose-types": ("dialect", "Return and function pointer mismatches that were only warnings"),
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
        return "pointer-padding"
    if "takes type size_t" in text or "non-allocating placement new" in text:
        return "size-type"
    if ("-Wint-conversion" in text or "cast from pointer to smaller" in text
            or re.search(r"cannot initialize .* with an rvalue of type 'int'|member reference type 'int' is not a pointer", text)):
        return "pointer-cast"
    if "__builtin_" in text or "va_list" in text or re.search(r"\bva_start\b", block):
        return "builtin"
    if "incomplete element type" in text:
        return "incomplete-array"
    if "cannot combine with previous" in text:
        return "typedef-keyword"
    if re.search(r"conflicting types|redeclaration of|redefinition of", text):
        return "redeclared"
    if "-Wreturn-mismatch" in text or "-Wincompatible-function-pointer-types" in text:
        return "loose-types"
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


def parse_layouts(stdout):
    layouts = {}
    for name, body in LAYOUT_RE.findall(stdout):
        size = re.search(r"^\s*Size:(\d+)", body, re.M)
        offsets = re.search(r"FieldOffsets: \[(.*)\]", body)
        layouts[name] = (size and size[1], offsets and offsets[1])
    return layouts


def blank(match):
    """Remove a match but keep its line breaks, so line numbers stay right."""
    return "\n" * match[0].count("\n")


def transform(text, variant):
    text = SECTION_RE.sub(blank, text)
    if variant == "native":
        # A struct that outgrew the padding after it leaves none, which C can't
        # express, so 1 byte stays.
        text = PADDING_RE.sub(r"[(long long)(\1) > 0 ? (\1) : 1]", CHECK_RE.sub(blank, text))
    elif variant == "ilp32":
        text = LONG_RE.sub("long long", text)
    return text


def write_trees(decomp, work):
    for variant in ("native", "checked", "ilp32"):
        shutil.rmtree(work / variant, ignore_errors=True)
        shutil.copytree(PORT_INCLUDE, work / variant / "port")
    made = set()
    for top in ("src", "include"):
        for path in sorted((decomp / top).rglob("*")):
            if path.suffix not in SOURCE_SUFFIXES + HEADER_SUFFIXES:
                continue
            text = path.read_text(encoding="utf-8", errors="surrogateescape")
            for variant in ("native", "checked", "ilp32"):
                out = work / variant / path.relative_to(decomp)
                if out.parent not in made:
                    out.parent.mkdir(parents=True, exist_ok=True)
                    made.add(out.parent)
                with open(out, "w", encoding="utf-8", errors="surrogateescape", newline="") as handle:
                    handle.write(transform(text, variant))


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
def frontend_command(clang, cxx, target, extra):
    """Ask the clang driver for the compiler command it would run. Running that
    command directly for each file halves the time a file takes."""
    placeholder = "input.cc" if cxx else "input.c"
    command = [
        clang, "-###", "-target", target, "-x", "c++" if cxx else "c",
        "-std=gnu++98" if cxx else "-std=gnu89", "-O0", "-DGODHAND_PORT",
        *extra, "-Iinclude", "-Iinclude/sce", "-ferror-limit=0", "-fno-color-diagnostics",
        "-Wno-error=implicit-function-declaration", placeholder,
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


def compile_file(clang, tree, source, target, extra):
    command = frontend_command(clang, not source.endswith(".c"), target, tuple(extra))
    return subprocess.run([*command, source], cwd=tree, capture_output=True, text=True, errors="replace")


def measure_file(clang, work, replaced, unit):
    source = unit["file"]
    dump = ["-c", "-o", os.devnull, "-Xclang", "-fdump-record-layouts-simple"]
    native = compile_file(clang, work / "native", source, TARGET, [*PORT_FLAGS, *dump])
    native_diagnostics = parse_diagnostics(native.stderr)
    native_errors = find_errors(native_diagnostics)
    if native.returncode != 0 and not native_errors:
        raise RuntimeError(f"{source}: the compiler failed without an error:\n{native.stderr[-2000:]}")
    ilp32 = compile_file(clang, work / "ilp32", source, ILP32_TARGET, ["-w", *PERMISSIVE, *PORT_FLAGS, *dump])
    compiled = not native_errors
    causes = collections.defaultdict(list)
    result = {**unit, "compiled": compiled, "compiled_without_replacements": compiled}
    if source in replaced:
        original = compile_file(clang, work / "native", source, TARGET, ["-c", "-o", os.devnull])
        result["compiled_without_replacements"] = not find_errors(parse_diagnostics(original.stderr))

    ilp32_errors = [d for d in find_errors(parse_diagnostics(ilp32.stderr))
                    if not LONG_SIDE_EFFECT_RE.search(d[3])]
    result["ilp32_check_failures"] = sum("negative size" in d[3] for d in ilp32_errors)

    if not compiled:
        for _, file, line, text, block in native_errors:
            causes[classify(text, block)].append(f"{file}:{line}: {text}")
        for _, file, line, text, block in ilp32_errors:
            cause = classify(text, block)
            if cause not in causes and "negative size" not in text:
                causes[cause].append(f"{file}:{line}: {text}")
        result["causes"] = {cause: found[0] for cause, found in sorted(causes.items())}
        return result

    checked = compile_file(clang, work / "checked", source, TARGET, ["-w", *PORT_FLAGS, "-fsyntax-only"])
    failed_checks = {(f, n) for k, f, n, t, _ in parse_diagnostics(checked.stderr) if k == "error"}
    native_layouts = parse_layouts(native.stdout)
    ilp32_layouts = parse_layouts(ilp32.stdout)
    result["failed_checks"] = len(failed_checks)
    result["changed_structs"] = sorted(
        name for name, layout in native_layouts.items()
        if name in ilp32_layouts and ilp32_layouts[name] != layout)
    result["truncates"] = sum(any(flag in d[3] for flag in TRUNCATION_FLAGS) for d in native_diagnostics)
    result["undeclared_calls"] = sum("implicit declaration of function" in d[3] or
                                     "implicitly declaring library function" in d[3] for d in native_diagnostics)
    return result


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
    inputs = [Path(__file__), EXCLUDED_FILE, *sorted(PORT_INCLUDE.rglob("*.h"))]
    key = hashlib.sha256("\0".join([
        *(path.read_text(encoding="utf-8") for path in inputs), commit, version]).encode()).hexdigest()
    if args.reuse and commit != "unknown" and results.is_file():
        data = json.loads(results.read_text(encoding="utf-8"))
        if data.get("key") == key:
            print("Reusing the saved results for this decompilation commit and compiler.")
            return data

    units, excluded, left_out = load_units(args.decomp)
    replaced = files_that_include(args.decomp, port_headers())
    args.build_dir.mkdir(parents=True, exist_ok=True)
    write_trees(args.decomp, args.build_dir)
    with concurrent.futures.ProcessPoolExecutor(args.jobs) as pool:
        measure_one = functools.partial(measure_file, clang, args.build_dir, replaced)
        files = list(pool.map(measure_one, units, chunksize=16))
    data = {"key": key, "commit": commit, "compiler": version, "target": TARGET,
            "excluded": excluded, "left_out": left_out, "missing_macros": missing_macros(args.decomp), "files": files}
    results.write_text(json.dumps(data), encoding="utf-8")
    return data


def total(files):
    files = list(files)
    return {"files": len(files), "functions": sum(f["functions"] for f in files),
            "bytes": sum(f["bytes"] for f in files)}


def summarize(data):
    files = data["files"]
    good = [f for f in files if f["compiled"]]
    checks = [f for f in good if f["failed_checks"]]
    layout = [f for f in good if f["failed_checks"] or f["changed_structs"]]
    truncates = [f for f in good if f["truncates"]]
    undeclared = [f for f in good if f["undeclared_calls"]]
    affected = {f["file"] for f in layout + truncates + undeclared}
    return {
        "matched": total(files),
        "compiled": total(good),
        "original": total(f for f in files if f["compiled_without_replacements"]),
        "checks": total(checks),
        "layout": total(layout),
        "truncates": total(truncates),
        "undeclared": total(undeclared),
        "clean": total(f for f in good if f["file"] not in affected),
    }


def row(label, part, whole):
    cells = [label]
    for unit in ("bytes", "functions", "files"):
        cells.append(f"{part[unit]:,} / {whole[unit]:,} ({100 * part[unit] / max(whole[unit], 1):.2f}%)")
    return "| " + " | ".join(cells) + " |"


def headline_markdown(data):
    s = summarize(data)
    head = "| | Bytes | Functions | Files |\n|---|---:|---:|---:|\n"
    names = ", ".join(f"`{name}`" for name in port_headers())
    left_out, missing = data["left_out"], data["missing_macros"]
    notes = [f"Left out of the port, and of these numbers: {left_out['functions']:,} matched functions "
             f"({left_out['bytes']:,} bytes) of the {', '.join(sorted({r[2] for r in excluded_ranges()}))}.", ""]
    if missing:
        notes += ["Macros without a replacement: " + ", ".join(f"`{m}`" for m in missing) + ".", ""]
    return "\n".join([
        "Matched C and C++ that compiles for 64-bit ARM macOS:", "",
        head + row("**Compiles**", s["compiled"], s["matched"]) + "\n"
        + row(f"With the decompilation's own {names}", s["original"], s["matched"]), "",
        *notes,
        "Of the code that compiles:", "",
        head + "\n".join([
            row("Uses a struct with the wrong layout on 64-bit", s["layout"], s["compiled"]),
            row("- of which the decompilation's own checks catch", s["checks"], s["compiled"]),
            row("Casts between pointers and 32-bit integers", s["truncates"], s["compiled"]),
            row("Calls a function that isn't declared", s["undeclared"], s["compiled"]),
            row("None of these problems found", s["clean"], s["compiled"]),
        ]), "",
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
    parser = argparse.ArgumentParser(description="Measure how much matched code compiles for 64-bit ARM macOS.")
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
