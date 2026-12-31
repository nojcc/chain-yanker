#!/usr/bin/env python3
"""Rewrite C for the PS2 so that its pointers stay 4 bytes long on a 64-bit system.

A pointer becomes a u32, an address in the block of memory that ps2host/memory.h makes, and each use of one becomes an
access to the block. So structures keep the layout that they have on the PS2, and data that holds addresses can be used
as it is. clang reads the code for a processor with 4-byte pointers, and the changes follow its syntax tree. Everything
else stays as it was written, line by line:

    Node* n = list->first;    u32 n = PTR(List *, list)->first;
    n->name = "door";         PTR(Node *, n)->name = text0_at;
    n->draw(n, 2);            CALL(void (*)(u32, int), PTR(Node *, n)->draw)(n, 2);

ps2/translated.h has those macros. What the code takes the address of has to be in the block:

  - A variable that the PS2 has at an address is there. Its name or the list of symbols says where.
  - A file's other variables, and its texts, get a place that belongs to the file.
  - A local variable goes on the thread's stack in the block, if something takes its address.
  - A function has a number instead: its address on the PS2, or one that is made from its name.

A function that works with floats rounds them as the PS2 does while it runs, which ps2host/rounding.h explains. What the
compiler works out from numbers in the code is rounded to the nearest one, and so is math with doubles, for which the PS2
has no instructions.

usage: translate.py code   INPUT OUTPUT --number N [OPTIONS] [-- FLAGS]
       translate.py bridge INPUT OUTPUT --renames FILE [--like-ps2 HEADER...] [OPTIONS] [-- FLAGS]
       translate.py view   INPUT OUTPUT --renames FILE --root FOLDER... [OPTIONS] [-- FLAGS]

code    Translates a file. N says which place is the file's, so it's different for every file of a program. The compiler
        needs -frounding-math for what this writes.
bridge  Writes C++ functions through which translated code calls the ones that the input declares, which aren't
        translated and take the host's pointers. They round as the host does, except those of the headers that are like
        the PS2. FILE gets macros that make translated code call them.
view    Translates the headers that the input includes from these folders, for C++ code that isn't translated. It gets a
        Ps2Host::Pointer for each pointer, except in the functions of the bridge. The headers go next to OUTPUT, which
        they include.

The flags are clang's. The code can include only its own headers and the compiler's, not the system's."""

import argparse
import bisect
import json
import re
import subprocess
import sys
import zlib
from pathlib import Path

# A processor with 4-byte pointers and otherwise the PS2's layouts. Only `long` has another size, so nothing may use it.
TARGET = ["-target", "arm64_32-apple-watchos9.0", "-ffreestanding", "-nostdlibinc", "-Wno-incompatible-sysroot"]
for name, kind in ("SIZE", "unsigned int"), ("PTRDIFF", "int"), ("INTPTR", "int"), ("UINTPTR", "unsigned int"):
    TARGET += [f"-U__{name}_TYPE__", f"-D__{name}_TYPE__={kind}"]
LONG = re.compile(r'''"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*'|'''
                  r"((?<!\blong )\blong\b(?! (?:long|double|(?:un)?signed long|int long)\b)|"
                  r"(?<![\w.])(?:0[xX][\da-fA-F]+|\d+)(?:[uU]?[lL]|[lL][uU])(?![\w.]))")

# The files' places, after the PS2's memory.
OWN_START, OWN_SIZE, OWN_COUNT = 0x08000000, 0x8000, 0x1000
# Where the numbers start for functions that have no address on the PS2.
NUMBER_START = 0xC0000000
# Before the name of a function that the bridge calls.
BRIDGE = "Host_"

# What makes clang print the syntax tree.
DUMP = ["-x", "c", "-fsyntax-only", "-fno-diagnostics-show-line-numbers", "-Xclang", "-ast-dump=json"]

# What a header has only for C++, in an #ifdef without other directives in it
CPP_ONLY = re.compile(r"^#ifdef __cplusplus\b[^\n]*\n((?:(?!#)[^\n]*\n)*)#endif[^\n]*\n", re.M)
# A name that the host's headers also have, for a type with another size on some systems
HOST_TYPES = re.compile(r"\b(u_long)\b")
LINE_MARKER = re.compile(r'^#(?:line)? (\d+) "((?:[^"\\]|\\.)*)".*$', re.M)
UNNAMED = re.compile(r"\((?:unnamed|anonymous)(?: \w+)? at (.*?):(\d+):(\d+)\)")
QUALIFIER = re.compile(r"\b(?:const|volatile)\b ?")
SMALL_TYPES = "char", "signed char", "unsigned char", "short", "unsigned short"
SEMICOLON = re.compile(r"(?:\s|/\*(?:[^*]|\*(?!/))*\*/)*;")
ATTRIBUTES = re.compile(r"(?:\s*__attribute__\s*\(\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\))*")
SMALL = ("int", "short", "unsigned short", "char", "signed char", "unsigned char", "_Bool")
DOUBLE_MATH = {"+": "Ps2_AddDoubles", "-": "Ps2_SubtractDoubles", "*": "Ps2_MultiplyDoubles", "/": "Ps2_DivideDoubles"}

# The functions of C's library that take pointers. The program has the host's, so only a bridge can call them.
LIBRARY = set("""atof atoi bsearch calloc free malloc memchr memcmp memcpy memmove memset printf puts qsort realloc snprintf
    sprintf sscanf strcat strchr strcmp strcpy strcspn strlen strncat strncmp strncpy strpbrk strrchr strspn strstr strtod
    strtok strtol strtoul vprintf vsnprintf vsprintf""".split())

# Parts of the syntax tree that stay as they are, apart from what is in them.
UNCHANGED = {
    "BreakStmt", "CaseStmt", "CharacterLiteral", "CompoundStmt", "ConditionalOperator", "ContinueStmt",
    "DefaultStmt", "DoStmt", "FloatingLiteral", "ForStmt", "GCCAsmStmt", "GotoStmt", "IfStmt",
    "ImplicitValueInitExpr", "InitListExpr", "IntegerLiteral", "LabelStmt", "NullStmt", "ParenExpr", "ReturnStmt", "StmtExpr", "StringLiteral",
    "SwitchStmt", "WhileStmt",
}
UNCHANGED_CASTS = {
    "BitCast", "FloatingCast", "FloatingToBoolean", "FloatingToIntegral", "IntegralCast", "IntegralToBoolean",
    "IntegralToFloating", "IntegralToPointer", "LValueBitCast", "LValueToRValue", "NoOp", "PointerToBoolean",
    "PointerToIntegral", "ToVoid",
}


class Unsupported(Exception):
    """Something that can't be translated, and where it is."""


def place(source, offset):
    """The file and the line that a compiler would name, which the last line marker before an offset says."""
    start, line, name = 0, 1, "?"
    for marker in LINE_MARKER.finditer(source, 0, offset + 1):
        start, line, name = marker.end() + 1, int(marker[1]), marker[2]
    return name, line + source.count("\n", start, offset)


def children(node):
    """What is in a node. clang keeps the values of an array apart if there are fewer than it holds."""
    return node.get("inner", []) + node.get("array_filler", [])


def body(function):
    return next((child for child in children(function) if child["kind"] == "CompoundStmt"), None)


def bare(node):
    """A node without the parentheses around it."""
    while node["kind"] == "ParenExpr":
        node = node["inner"][0]
    return node


def whole(node):
    """What something in memory is a part of: a variable, or what a pointer leads to."""
    while True:
        inner = node["inner"][:1] if node["kind"] in ("ParenExpr", "MemberExpr") and not node.get("isArrow") else []
        if node["kind"] == "ArraySubscriptExpr":
            inner = [n["inner"][0] for n in node["inner"] if n.get("castKind") == "ArrayToPointerDecay"]
        if not inner:
            return node
        node = inner[0]


def unnamed(file, line, column):
    """A name for a structure or an enumeration that has none. Two headers can have one at the same place."""
    return "unnamed_{}_{}_{}".format(re.sub(r"\W", "", Path(file).stem), line, column)


def parse_type(text):
    """Return a type as clang writes it in parts: a name, ("*", type, qualifiers), ("[", type, count) or
    ("(", type, parameters, ending), where the ending is "()" if nothing is known about the parameters, or "..."."""

    def group(text):
        """Where the brackets start that end the text."""
        depth = 0
        for position in range(len(text) - 1, -1, -1):
            depth += (text[position] in ")]") - (text[position] in "([")
            if depth == 0:
                return position
        raise Unsupported(f"the type {text}")

    def split(text):
        parts = [""]
        for character in text:
            if character == "," and parts[-1].count("(") == parts[-1].count(")"):
                parts.append("")
            else:
                parts[-1] += character
        return [part.strip() for part in parts]

    def build(kind, rest):
        rest = rest.strip()
        if not rest:
            return kind
        if rest[0] == "*":
            qualifiers = re.match(r"\*((?:\s*(?:const|volatile|restrict|__restrict)\b)*)", rest)
            return build(("*", kind, qualifiers[1].split()), rest[qualifiers.end():])
        start = group(rest)
        inside = rest[start + 1:-1].strip()
        if rest[start] == "[":
            return build(("[", kind, inside), rest[:start])
        if start == 0 and inside[:1] in ("*", "(", "["):
            return build(kind, inside)
        parameters = split(inside)
        ending = "()" if not inside else "..." if parameters[-1] == "..." else ""
        known = [parse_type(part) for part in parameters if part not in ("", "...", "void")]
        return build(("(", kind, known, ending), rest[:start])

    text = UNNAMED.sub(lambda found: unnamed(*found.groups()), text).replace(" __attribute__((noreturn))", "")
    name = re.match(r"\w+(?:\s+\w+)*", text)
    if not name or "__attribute__" in text:
        raise Unsupported(f"the type {text}")
    return build(name[0], text[name.end():])


class Symbols:
    """The addresses that names have on the PS2."""

    def __init__(self, path):
        self.text = "\n" + Path(path).read_text(encoding="utf-8") if path else ""

    def address(self, name):
        found = re.fullmatch(r"(?:func|D|lbl|jtbl)_([0-9A-F]{8})", name)
        if not found:
            start = self.text.find(f"\n{name} = 0x")
            found = re.compile(r"\n\w+ = 0x([0-9A-Fa-f]+)").match(self.text, start) if start >= 0 else None
        return int(found[1], 16) if found else None


class Translator:
    """Translates a file's text, by the syntax tree that clang made of it."""

    def __init__(self, source, tree, symbols, number=0):
        self.source, self.tree, self.symbols, self.number = source, tree, symbols, number
        self.starts = [0]    # where the files start in the text
        self.types = {}      # the types that came up, in parts
        self.typedefs = {}   # what each typedef's name stands for
        self.typeofs = {}    # and each typeof
        self.places = {}     # how to write a local variable that isn't there any more, by its id
        self.locals = set()  # the ids of the current function's variables
        self.framed = set()  # the ones among them that go on the stack in the block
        self.frame = {}      # their names there, and declarations
        self.moved = []      # the function's own types, which have to come before those
        self.own = {}        # the file's own variables and texts: a declaration and a first value for each name
        self.texts = {}      # the names of the texts
        self.shared = set()  # the names of the file's variables that other files can use
        self.numbers = {}    # the functions that need a number
        self.runs = False    # whether this is in a function, and not in something that has to be a constant
        self.defined = {n["name"] for n in tree["inner"] if n["kind"] == "VarDecl" and n.get("storageClass") != "extern"}
        self.read_types(tree)

    # The text

    def file(self, _):
        """The file that clang names in types."""
        return "<stdin>"

    def where(self, offset):
        """The file and the line that a compiler would name."""
        return place(self.source, offset)

    def fail(self, node, message):
        raise Unsupported("{}:{}: error: can't translate {}".format(*self.where(self.span(node)[0] or 0), message))

    @staticmethod
    def span(node):
        """Where a node's text starts and ends, or None twice if it has none."""
        begin, end = (node.get("range", {}).get(side, {}) for side in ("begin", "end"))
        begin, end = begin.get("expansionLoc", begin), end.get("expansionLoc", end)
        if "offset" not in begin or "offset" not in end:
            return None, None
        return begin["offset"], end["offset"] + end["tokLen"]

    def original(self, node):
        return self.source[slice(*self.span(node))]

    def apply(self, start, end, changes):
        """The text from start to end with changes, each of which is a start, an end and the new text. Every line keeps
        its number."""
        parts = []
        for begin, stop, new in sorted(changes, key=lambda change: change[:2]):
            if start <= begin < end:  # and not a second time
                old = self.source[begin:stop]
                parts += [self.source[start:begin], new, "\n" * (old.count("\n") - new.count("\n"))]
                start = stop
        return "".join(parts) + self.source[start:end]

    def text(self, node):
        """A node's text, translated."""
        return self.apply(*self.span(node), self.changes(node))

    def changes(self, node):
        """The changes to a node's text."""
        kind = node.get("kind")
        if self.runs and self.float_type(node) and self.is_worked_out(node):
            return [(*self.span(node), f"CONSTANT({self.float_type(node)}, {self.constant(node)})")]
        if hasattr(self, f"do_{kind}"):
            new = getattr(self, f"do_{kind}")(node)
            if new is not None:
                return new if isinstance(new, list) else [(*self.span(node), new)]
        elif kind and kind not in UNCHANGED:
            self.fail(node, kind)
        return [change for child in children(node) for change in self.changes(child)]

    def constant(self, node):
        """The text of something that has to be a constant."""
        before, self.runs = self.runs, False
        text = self.text(node)
        self.runs = before
        return text

    # Floats

    @staticmethod
    def float_type(node, field="type"):
        """"float" or "double", if something has that type."""
        written = node.get(field, {})
        kind = QUALIFIER.sub("", written.get("desugaredQualType", written.get("qualType", "")))
        return kind if kind in ("float", "double") else None

    def has_floats(self, node):
        return self.float_type(node) == "float" or any(self.has_floats(child) for child in children(node))

    @staticmethod
    def is_worked_out(node):
        """Whether the compiler makes a number out of others that are written in the code."""

        def is_written(node):
            if node["kind"] in ("BinaryOperator", "CStyleCastExpr", "ImplicitCastExpr", "ParenExpr", "UnaryOperator"):
                return all(is_written(child) for child in children(node))
            return node["kind"] in ("CharacterLiteral", "FloatingLiteral", "IntegerLiteral", "UnaryExprOrTypeTraitExpr") or \
                node.get("referencedDecl", {}).get("kind") == "EnumConstantDecl"

        return node["kind"] in ("BinaryOperator", "CStyleCastExpr", "ImplicitCastExpr") and is_written(node)

    def rounded(self, node):
        """A conversion that the PS2 has no instruction for. It makes the nearest float."""
        inner = node["inner"][0]
        if node["castKind"] == "IntegralToFloating" and "long long" in self.resolve(self.type_of(inner)):
            self.fail(node, "a number of 8 bytes that becomes a float")
        if self.runs and node["castKind"] == "FloatingCast" and self.float_type(node) == "float":
            return f"Ps2_DoubleToFloat({self.text(inner)})"
        return None

    # Types

    def read_types(self, node):
        """Collect the typedefs, and name the structures and enumerations that have no name, so that every type can be
        written."""
        nodes = children(node)
        for child, following in zip(nodes, nodes[1:] + [{}]):
            kind, written = child.get("kind"), child.get("type", {})
            if written.get("qualType", "").startswith("typeof") and "desugaredQualType" in written:
                self.typeofs[written["qualType"]] = written["desugaredQualType"]
            if kind == "TypedefDecl" and child["name"] != "__builtin_va_list":  # which is the host's
                self.typedefs[child["name"]] = self.type_of(child)
            elif kind in ("RecordDecl", "EnumDecl") and "name" not in child and not following.get("isImplicit"):
                name = following.get("name")
                if following.get("kind") != "TypedefDecl" or following["type"]["qualType"].split(" ")[-1] != name:
                    offset = child["loc"].get("offset", 0)
                    name = unnamed(self.file(offset), *self.position(offset))
                child["tag"] = name
            self.read_types(child)

    def position(self, offset):
        """The line and the column that clang gives in the type of something without a name."""
        start = self.starts[bisect.bisect(self.starts, offset) - 1]
        return self.source.count("\n", start, offset) + 1, offset - max(self.source.rfind("\n", 0, offset), start - 1)

    def type_of(self, node):
        written = node["type"]["qualType"]
        if "typeof" in written:
            for typeof, meaning in self.typeofs.items():
                written = written.replace(typeof, meaning)
        if written not in self.types:
            self.types[written] = parse_type(written)
        return self.types[written]

    def resolve(self, kind):
        """What a type is, without qualifiers and typedefs."""
        while isinstance(kind, str):
            kind = QUALIFIER.sub("", kind).strip()
            if kind not in self.typedefs:
                break
            kind = self.typedefs[kind]
        return kind

    def is_pointer(self, kind):
        return not isinstance(self.resolve(kind), str)

    def target(self, kind):
        """What a pointer or an array points to."""
        return self.resolve(kind)[1]

    def has_pointer(self, kind):
        """Whether a pointer is written in a type."""
        return not isinstance(kind, str) and (
            kind[0] == "*" or self.has_pointer(kind[1]) or
            kind[0] == "(" and any(self.is_pointer(parameter) for parameter in kind[2]))

    def parameter(self, kind):
        """The type that a parameter has: a pointer, if it's written as an array or a function."""
        resolved = self.resolve(kind)
        return kind if resolved[0] not in "[(" else ("*", resolved[1] if resolved[0] == "[" else resolved, [])

    def pointer(self, kind, is_result=False):
        """How to write a pointer's type."""
        return "volatile u32" if "volatile" in kind[2] else "u32"

    def declare(self, kind, name="", is_result=False):
        """C that declares a name with this type."""
        if isinstance(kind, str):
            return f"{re.sub(r'(?<!long )\blong\b(?! long| double)', 'int', kind)} {name}".rstrip()  # as in sizeof's type
        if kind[0] == "*":
            return f"{self.pointer(kind, is_result)} {name}".rstrip()
        if kind[0] == "[":
            return self.declare(kind[1], f"{name}[{kind[2]}]")
        parameters = [self.declare(self.parameter(parameter)) for parameter in kind[2]]
        parameters += ["..."] if kind[3] == "..." else [] if parameters or kind[3] == "()" else ["void"]
        return self.declare(kind[1], f"{name}({', '.join(parameters)})", True)

    def host(self, kind, address):
        """The host's pointer to something of this type at an address."""
        return f"PTR({self.declare(kind, '*' if isinstance(kind, str) or kind[0] == '*' else '(*)')}, {address})"

    def size(self, kind):
        """How far adding 1 moves a pointer to this type."""
        return "1" if self.resolve(kind) == "void" or self.resolve(kind)[0] == "(" else f"(u32)sizeof({self.declare(kind)})"

    # Declarations

    def declarations(self, nodes, moves_types=False):
        """The changes to declarations that follow each other. Several can share a part of the text: int a, *b;"""
        changes, group, group_end = [], [], 0
        for node in nodes + [None]:
            begin, end = self.span(node) if node else (group_end, 0)
            if begin is None or node and (node.get("isImplicit") or node["kind"].endswith("Attr")):
                continue
            if group and begin >= group_end:
                changes += self.group(group, group_end, moves_types)
                group = []
            group.append(node)
            group_end = max(group_end, ATTRIBUTES.match(self.source, end).end())
        return changes

    def group(self, nodes, end, moves_types):
        named = [n for n in nodes if n["kind"] in ("FieldDecl", "FunctionDecl", "TypedefDecl", "VarDecl") and "name" in n]
        moves_types = moves_types and any(n["kind"] in ("EnumDecl", "RecordDecl", "TypedefDecl") for n in nodes)
        written = [self.say(node) for node in named]
        if all(new is None for new in written) and not moves_types:
            return [change for node in nodes for change in self.inside(node)]
        if any(isinstance(new, list) for new in written):
            return [change for new in written for change in new or []]
        types = [self.text(n) + self.attributes(n, self.span(n)[1])
                 for n in nodes if n["kind"] in ("RecordDecl", "EnumDecl") and n.get("inner")]
        others = []
        for node, new in zip(named, written):
            (types if node["kind"] == "TypedefDecl" else others).append(self.plain(node) if new is None else new)
        if moves_types:
            self.moved += [LINE_MARKER.sub("", text).replace("\n", " ") + ";" for text in types]
            types = []
        # If a macro has the declarations, it has the last semicolon too.
        ending = "" if SEMICOLON.match(self.source, end) else ";"
        return [(min(self.span(node)[0] for node in nodes), end, "; ".join(filter(None, types + others)) + ending)]

    def inside(self, node):
        """The changes to a declaration that stays as it is."""
        if node["kind"] in ("RecordDecl", "EnumDecl"):
            return self.changes(node)
        return [change for child in children(node) if not re.search("Attr|Type|ParmVarDecl", child["kind"])
                for change in self.changes(child)]

    def say(self, node):
        """What to write for one declaration, or changes to its text, or None if it stays as it is."""
        kind = self.type_of(node)
        new = None
        if node["kind"] == "FunctionDecl" and body(node):
            new = self.function(node)
        elif node["kind"] == "VarDecl":
            new = self.variable(node, kind)
        # clang has worked out the types that depend on another one, or on the size of a pointer.
        depends = "typeof" in node["type"]["qualType"] or any(child["kind"] == "ModeAttr" for child in children(node)) or \
            kind[0] == "[" and re.search(r"sizeof\s*\([^()]*\*", self.original(node))
        return self.plain(node) if new is None and (depends or self.has_pointer(kind)) else new

    def plain(self, node):
        """A declaration on its own."""
        words = ["typedef"] if node["kind"] == "TypedefDecl" else []
        words += [node["storageClass"]] if node.get("storageClass") not in (None, "register") else []
        words += ["inline"] if node.get("inline") else []
        new = " ".join([*words, self.declare(self.type_of(node), node["name"])]) + self.attributes(node)
        first = self.first_value(node)
        if node.get("isBitfield"):
            return f"{new} : {self.text(node['inner'][0])}"
        return f"{new} = {self.text(first)}" if first else new

    def attributes(self, node, start=0):
        return "".join(f" __attribute__(({self.apply(*self.span(child), self.arguments(child)).replace('_Alignas', 'aligned')}))"
                       for child in children(node) if child["kind"].endswith("Attr") and child["kind"] != "ModeAttr"
                       and (self.span(child)[0] or -1) >= start and not child.get("implicit"))

    def arguments(self, attribute):
        """The changes to what is in an attribute."""
        return [change for child in children(attribute) for change in self.changes(child)]

    @staticmethod
    def first_value(node):
        return next((n for n in children(node) if not n["kind"].endswith("Attr")), None) if node.get("init") else None

    def do_RecordDecl(self, node):
        changes = self.declarations(children(node))
        changes += [change for child in children(node) if child["kind"].endswith("Attr") for change in self.arguments(child)]
        brace = self.source.find("{", *self.span(node)) if node["kind"] == "EnumDecl" or node.get("completeDefinition") else -1
        if "tag" in node and brace >= 0:
            changes.append((brace, brace, node["tag"] + " "))
        return changes

    do_EnumDecl = do_RecordDecl

    def do_DeclStmt(self, node):
        return self.declarations(node["inner"], bool(self.framed & self.locals))

    def do_TranslationUnitDecl(self, node):
        return self.declarations(node["inner"])

    # Variables

    def variable(self, node, kind):
        """What to write for a variable, or None if it stays where it is."""
        name, first, storage, is_local = node["name"], self.first_value(node), node.get("storageClass"), node["id"] in self.locals
        address = None if is_local else self.symbols.address(name)
        if node.get("tls") or address is not None and first:
            self.fail(node, f"{name}, which the PS2 has at an address, with a value" if first else "a thread's own variable")
        if storage == "extern":
            return f"extern const u32 {name}_at" if address is None and name not in self.defined else ""
        if is_local and storage != "static":
            return self.framed_variable(node, kind, first) if node["id"] in self.framed else None
        if address is None:
            own = self.add_own(name, kind, first, self.attributes(node), not is_local)
            if is_local:
                self.places[node["id"]] = f"(*{self.host(kind, f'{own}_at')})"
            elif storage != "static":
                self.shared.add(name)
        return ""

    def add_own(self, name, kind, first, attributes="", is_global=False):
        """Give something a place that belongs to the file. Returns its name there."""
        while not is_global and (name in self.own or name in self.defined):
            name += "_"
        value = self.constant(first) if first else self.own.get(name, (None, None))[1]
        self.own[name] = self.declare(kind, name) + attributes, value
        return name

    def framed_variable(self, node, kind, first):
        """Give a variable a place on the stack in the block. Returns what sets its first value."""
        name, inner = node.get("name", "unnamed"), kind
        while inner[0] == "[":
            if not inner[2].isdigit():
                self.fail(node, f"{name}, an array whose length isn't constant, if something takes its address")
            inner = inner[1]
        while name in self.frame:
            name += "_"
        # The PS2's compiler puts arrays at a multiple of 16.
        attributes = " __attribute__((aligned(16)))" if kind[0] == "[" else self.attributes(node)
        self.frame[name] = QUALIFIER.sub("", self.declare(kind, name)) + attributes
        self.places[node["id"]] = f"FRAME->{name}"
        if first and (first["kind"] == "InitListExpr" or self.resolve(kind)[0] == "["):
            value = self.text(first)
            return f"COPY(&FRAME->{name}, ({self.declare(kind)}){value if value[0] == '{' else '{' + value + '}'})"
        return f"FRAME->{name} = {self.text(first)}" if first else ""

    def function(self, node):
        """The changes to a function's definition."""
        parameters = [n for n in node["inner"] if n["kind"] == "ParmVarDecl"]
        self.locals, self.framed, self.frame, self.moved = set(), set(), {}, []
        self.look_for_variables(body(node))
        copies = [f"{self.places[p['id']]} = {p['name']};" for p in parameters if p["id"] in self.framed
                  and self.framed_variable(p, self.parameter(self.type_of(p)), None) == ""]
        self.runs = True
        changes, start = self.changes(body(node)), self.span(body(node))[0]
        self.runs = False
        first = ["ENTER_FLOATS"] if self.has_floats(body(node)) else []
        if self.frame:
            members = " ".join(f"{written}; GUARD({name})" for name, written in self.frame.items())
            first += [*self.moved, f"struct frame_ {{ {members} }}; ENTER_FRAME(struct frame_);"]
            first += [f"GUARD_ON({name})" for name in self.frame]
        first += [f"CUT({p['name']})" for p in parameters if "name" in p and self.resolve(self.type_of(p)) in SMALL_TYPES]
        if first:
            changes.append((start, start + 1, " ".join(["{", *first, *copies, ""])))
        if node["name"] in LIBRARY:
            self.fail(node, f"{node['name']}, which would replace the one that the host's code uses")
        kind = self.type_of(node)
        names = [self.declare(self.parameter(self.type_of(p)), p.get("name", f"unused{i}")) for i, p in enumerate(parameters)]
        names += ["..."] if kind[3] == "..." else [] if names else ["void"]
        words = [node["storageClass"]] if "storageClass" in node else []
        words += ["inline"] if node.get("inline") else []
        if not words:
            self.numbers[node["name"]] = None
        head = " ".join([*words, self.declare(kind[1], f"{node['name']}({', '.join(names)})", True)])
        self.locals = set()
        return [(self.span(node)[0], start, head + " "), *changes]

    def look_for_variables(self, node, is_subscripted=False):
        """Note a function's variables, and the ones that something takes the address of."""
        kind = node.get("kind")
        if kind == "VarDecl":
            self.locals.add(node["id"])
        if kind == "UnaryOperator" and node["opcode"] == "&" or \
                node.get("castKind") == "ArrayToPointerDecay" and not is_subscripted:
            self.framed.add(whole(node["inner"][0]).get("referencedDecl", {}).get("id"))
        for child in children(node):
            self.look_for_variables(child, kind == "ArraySubscriptExpr")

    def do_ConstantExpr(self, node):
        return self.constant(node["inner"][0])

    # Addresses

    def address(self, node):
        """The address of something in memory."""
        root = whole(node)
        if root["kind"] == "StringLiteral":
            key = self.original(root), root["type"]["qualType"]
            if key not in self.texts:
                self.texts[key] = self.add_own(f"text{len(self.texts)}", self.type_of(root), root)
            return f"{self.texts[key]}_at"
        if root["kind"] not in ("ArraySubscriptExpr", "DeclRefExpr", "MemberExpr", "UnaryOperator"):
            self.fail(node, "the address of something that isn't in the PS2's memory")
        return f"ADDRESS(&{self.text(node)})"

    def do_DeclRefExpr(self, node):
        variable = node["referencedDecl"]
        name = variable.get("name")
        if variable["id"] in self.places:
            return self.places[variable["id"]]
        if variable["kind"] != "VarDecl" or variable["id"] in self.locals:
            return None
        address = self.symbols.address(name)
        where = f"{name}_at" if address is None else f"0x{address:08X} /* {name} */"
        return f"(*{self.host(self.type_of(variable), where)})"

    def do_ImplicitCastExpr(self, node):
        kind, inner = node["castKind"], node["inner"][0]
        if kind == "ArrayToPointerDecay":
            return self.address(inner)
        if kind == "FunctionToPointerDecay":
            return self.function_value(inner)
        if kind == "NullToPointer":
            return "0"
        if kind not in UNCHANGED_CASTS:
            self.fail(node, f"the conversion {kind}")
        return self.rounded(node)

    def function_value(self, node):
        """A function that isn't called: its number, or the address in a pointer to it."""
        node = bare(node)
        while node["kind"] == "UnaryOperator" and node["opcode"] in "*&":
            node = bare(node["inner"][0])
        if node.get("referencedDecl", {}).get("kind") != "FunctionDecl":
            return self.text(node)
        self.numbers[node["referencedDecl"]["name"]] = None
        return f"NUMBER_{node['referencedDecl']['name']}"

    def do_CStyleCastExpr(self, node):
        if node["castKind"] not in UNCHANGED_CASTS | {"NullToPointer"}:
            self.fail(node, f"the conversion {node['castKind']}")
        kind = self.type_of(node)
        if self.has_pointer(kind) or "typeof" in node["type"]["qualType"]:
            return f"({self.declare(kind)}){self.text(node['inner'][0])}"
        return self.rounded(node)

    # Expressions with pointers

    def do_MemberExpr(self, node):
        base, is_arrow = node["inner"][0], node["isArrow"]
        while base["kind"] == "MemberExpr" and not base["name"]:  # a structure without a name in another one
            base, is_arrow = base["inner"][0], base["isArrow"]
        if is_arrow:
            return f"{self.host(self.target(self.type_of(base)), self.text(base))}->{node['name']}"
        return f"{self.text(base)}.{node['name']}"

    def do_ArraySubscriptExpr(self, node):
        base, index = node["inner"]
        if not self.is_pointer(self.type_of(base)):
            base, index = index, base
        written = self.text(index)
        if self.resolve(self.type_of(index)) not in SMALL:
            written = f"(int)({written})"  # 0xFFFFFFFF is the element before the first
        if base.get("castKind") == "ArrayToPointerDecay" and whole(base["inner"][0])["kind"] != "StringLiteral":
            return f"{self.text(base['inner'][0])}[{written}]"
        return f"{self.host(self.target(self.type_of(base)), self.text(base))}[{written}]"

    def do_UnaryOperator(self, node):
        operator, inner = node["opcode"], node["inner"][0]
        kind = self.type_of(inner)
        if operator == "*":
            target = self.target(kind)
            return self.text(inner) if self.resolve(target)[0] == "(" else f"(*{self.host(target, self.text(inner))})"
        if operator == "&":
            pointer = bare(inner)
            if pointer["kind"] == "UnaryOperator" and pointer["opcode"] == "*":
                return f"({self.text(pointer['inner'][0])})"
            return self.function_value(inner) if self.resolve(kind)[0] == "(" else self.address(inner)
        if operator in ("++", "--") and self.is_pointer(kind):
            size = ("-" if operator == "--" else "") + self.size(self.target(kind))
            return f"PostAdd(&{self.text(inner)}, {size})" if node.get("isPostfix") else f"({self.text(inner)} += {size})"
        if operator in ("++", "--") and self.float_type(node) == "double":
            self.fail(node, f"{operator} with a double")
        return None

    def do_BinaryOperator(self, node):
        first, second = node["inner"]
        operator, pointers = node["opcode"], [self.is_pointer(self.type_of(n)) for n in (first, second)]
        if self.runs and self.float_type(node, "computeResultType") == "double":
            convert = "Ps2_DoubleToFloat" if self.float_type(node) == "float" else ""
            return f"UPDATE({self.text(first)}, {DOUBLE_MATH[operator[0]]}, {self.text(second)}, {convert})"
        if self.runs and self.float_type(node) == "double" and operator in DOUBLE_MATH:
            return f"{DOUBLE_MATH[operator]}({self.text(first)}, {self.text(second)})"
        if operator not in ("+", "-", "+=", "-=") or not any(pointers):
            return None
        if all(pointers):
            return f"ELEMENTS({self.text(first)} - {self.text(second)}, {self.size(self.target(self.type_of(first)))})"
        if pointers[1]:
            first, second = second, first
        size = self.size(self.target(self.type_of(first)))
        return f"({self.text(first)} {operator} (u32)({self.text(second)}){'' if size == '1' else ' * ' + size})"

    do_CompoundAssignOperator = do_BinaryOperator

    def do_CallExpr(self, node):
        called, *arguments = node["inner"]
        while called["kind"] == "ParenExpr" or called.get("castKind") in ("FunctionToPointerDecay", "BuiltinFnToFnPtr") or \
                called["kind"] == "UnaryOperator" and self.resolve(self.type_of(called))[0] == "(":
            called = called["inner"][0]
        written = [self.text(argument) for argument in arguments]
        name = called.get("referencedDecl", {}).get("name", "")
        if called.get("referencedDecl", {}).get("kind") != "FunctionDecl":
            kind = self.resolve(self.type_of(called))
            _, result, parameters, ending = self.resolve(kind[1]) if kind[0] == "*" else kind
            if ending == "()":  # the arguments say what the parameters are
                parameters, ending = [self.parameter(self.type_of(argument)) for argument in arguments], ""
            name = f"CALL({self.declare(('(', result, parameters, ending), '(*)')}, {self.text(called)})"
        elif name.startswith("__builtin_") and self.symbols.address(name) is None:  # it takes the host's pointers
            written = [f"PTR(void *, {new})" if self.is_pointer(self.type_of(argument)) else new
                       for new, argument in zip(written, arguments)]
            if self.is_pointer(self.type_of(node)):
                return f"ADDRESS({name}({', '.join(written)}))"
        elif name in LIBRARY:
            self.fail(node, f"{name}, unless it's in the bridge")
        return f"{name}({', '.join(written)})"

    def do_UnaryExprOrTypeTraitExpr(self, node):
        if "argType" in node:
            return f"(u32){node['name']}({self.declare(self.type_of({'type': node['argType']}))})"
        return [(self.span(node)[0],) * 2 + ("(u32)",), *self.changes(node["inner"][0])]

    def do_OffsetOfExpr(self, node):
        return "(u32)" + self.original(node)

    def do_VAArgExpr(self, node):
        return f"__builtin_va_arg({self.text(node['inner'][0])}, {self.declare(self.type_of(node))})"

    def do_CompoundLiteralExpr(self, node):
        return f"({self.declare(self.type_of(node))}){self.text(node['inner'][0])}"

    # The whole file

    def number_of(self, name, is_static=False):
        """The PS2's address of a function, or a number that is made from its name."""
        name = name.removeprefix(BRIDGE)
        address = self.symbols.address(name)
        if address is not None:
            return address
        file = Path(self.where(len(self.source))[0]).name if is_static else ""
        return NUMBER_START + (zlib.crc32(f"{file}:{name}".encode()) & 0xFFFFFFF) * 4

    def translate(self):
        text = self.apply(0, len(self.source), self.changes(self.tree))
        functions = {n["name"]: n for n in self.tree["inner"] if n["kind"] == "FunctionDecl" and body(n)}
        numbers = {name: self.number_of(name, name in functions and "static" == functions[name].get("storageClass"))
                   for name in self.numbers}
        values = {name: own for name, own in self.own.items() if own[1] is not None}
        own = {**values, **self.own}
        first = ['#include "ps2/translated.h"']
        first += [f"enum {{ NUMBER_{name} = (int)0x{number:08X} }};" for name, number in numbers.items()]
        first += [f"{'extern' if name in self.shared else 'static'} const u32 {name}_at;" for name in own]
        last = []
        if own:
            last += [f"#define OWN_AT 0x{OWN_START + self.number * OWN_SIZE:08X}u",
                     f"struct own_ {{ {' '.join(f'{written};' for written, _ in own.values())} }};",
                     f'_Static_assert(sizeof(struct own_) <= {OWN_SIZE}, "the variables don\'t fit in the file\'s place");']
        for name in own:
            last += [f"{'' if name in self.shared else 'static '}const u32 {name}_at = OWN({name});", f"#define {name}_at OWN({name})"]
        if values:
            last += [f"static const struct {{ {' '.join(f'{written};' for written, _ in values.values())} }} own_values = {{",
                     *[f"    {value}," for _, value in values.values()], "};"]
        entries = [f"    {{0x{number:08X}, (Ps2HostFunction){name}}}," for name, number in numbers.items() if name in functions]
        if entries:
            last += ["static const Ps2TranslatedFunction own_functions[] = {", *entries, "};"]
        last += [f"const Ps2TranslatedFile Ps2_file{self.number} = {{"
                 f"{f'own_functions, {len(entries)}' if entries else '0, 0'}, {'OWN_AT, sizeof(struct own_)' if own else '0, 0'}, "
                 f"{'sizeof(own_values), &own_values' if values else '0, 0'}}};"]
        return "\n".join([*first, text, *last, ""])

    def bridge(self, header, like_ps2):
        """C++ functions that call the ones that the text declares, and macros that make translated code use them."""
        functions, macros, entries = [], [], []
        for name, node in {n["name"]: n for n in self.tree["inner"] if n["kind"] == "FunctionDecl" and not body(n)}.items():
            _, result, parameters, ending = self.type_of(node)
            called, file = name, "/" + self.where(self.span(node)[0])[0]
            is_like_ps2 = any(file.endswith("/" + like) for like in like_ps2)
            if any(self.is_pointer(kind) for kind in [result, *parameters]) or not is_like_ps2:
                called = BRIDGE + name
                arguments = ", ".join(f"Ps2Argument{{a{i}}}" if self.is_pointer(kind) else f"a{i}" for i, kind in enumerate(parameters))
                named = [self.declare(self.parameter(kind), f"a{i}") for i, kind in enumerate(parameters)]
                head = self.declare(result, f"{called}({', '.join(named + ['...'] * (ending == '...'))})")
                rounding = "" if is_like_ps2 else "const Ps2Host::HostRounding rounding; "
                functions.append(f"{head} {{ {rounding}return {'Ps2Host::AddressOf' if self.is_pointer(result) else ''}({name}({arguments})); }}")
                macros.append(f"#define {name} {called}")
            entries.append(f"    {{0x{self.number_of(name):08X}, reinterpret_cast<Ps2HostFunction>({called})}},")
        text = [f'#include "{header}"', '#include "ps2/translated.h"', 'extern "C" {', *functions,
                "static const Ps2TranslatedFunction own_functions[] = {", *entries, "};",
                f"extern const Ps2TranslatedFile Ps2_file{self.number} = {{own_functions, {len(entries)}, 0, 0, 0, nullptr}};", "}", ""]
        return "\n".join(text), "\n".join(macros) + "\n"


class View(Translator):
    """Translates headers for the host's C++, in their places."""

    def __init__(self, files, tree, symbols, bridged):
        self.files, self.bridged = files, bridged
        super().__init__("".join(files.values()), tree, symbols)

    def read_types(self, node):
        self.starts = [0]
        for text in self.files.values():
            self.starts.append(self.starts[-1] + len(text))
        super().read_types(node)

    def file(self, offset):
        return list(self.files)[bisect.bisect(self.starts, offset) - 1]

    def where(self, offset):
        return self.file(offset), self.position(offset)[0]

    def pointer(self, kind, is_result=False):
        return f"Ps2Host::{'Address' if is_result else 'Pointer'}<{self.declare(kind[1])}>"

    def declare(self, kind, name="", is_result=False):
        if kind[0] == "(" and sum(self.resolve(parameter) not in ("float", "double") for parameter in kind[2]) > 8:
            # Some systems don't pass a structure in the way of a number once they have run out of registers.
            kind = "(", kind[1], ["unsigned int" if self.is_pointer(parameter) else parameter for parameter in kind[2]], kind[3]
        return super().declare(kind, name, is_result)

    def say(self, node):
        if node["name"] in self.bridged:
            return None
        new = super().say(node)
        # The size can be worked out with a cast that C++ doesn't allow, from a pointer to an int.
        return self.plain(node) if new is None and node["kind"] == "TypedefDecl" and self.type_of(node)[0] == "[" else new

    def function(self, node):
        return []  # an inline function works with the host's pointers

    def variable(self, node, kind):
        if node.get("storageClass") != "extern":
            return None
        name, address = node["name"], self.symbols.address(node["name"])
        array = "({})" if kind[0] == "[" else "{}"
        where = f"{name}_at" if address is None else f"0x{address:08X}"
        # Another header can declare it too.
        return f"\n#ifndef {name}_here\n#define {name}_here\n" + \
            (f'extern "C" const unsigned int {name}_at; ' if address is None else "") + \
            f"inline {self.declare(kind, array.format('&' + name))} = " \
            f"*reinterpret_cast<{self.declare(kind, array.format('*'))}>(PS2HOST_MEMORY + {where});\n#endif\n"

    @staticmethod
    def leave_out(text):
        """The headers are read as C, so what they have only for C++ isn't translated. Only the linkage stays."""
        def choose(block):
            code = re.sub(r"/\*.*?\*/|//[^\n]*", "", block[1], flags=re.S).strip()
            return block[0] if code in ('extern "C" {', "}") else "\n" * block[0].count("\n")
        return CPP_ONLY.sub(choose, text)

    def translate(self):
        """The new text of each file."""
        nodes = {}
        for node in self.tree["inner"]:
            if self.span(node)[0] is not None:
                nodes.setdefault(self.where(self.span(node)[0])[0], []).append(node)
        return {file: HOST_TYPES.sub(r"ps2_\1", self.leave_out(self.apply(start, start + len(text), self.declarations(nodes.get(file, [])))))
                for start, (file, text) in zip(self.starts, self.files.items())}


def run(command, given=None, explain=lambda messages: messages):
    """What a command prints, with a character for each byte. The program ends if it fails."""
    done = subprocess.run(command, input=given, capture_output=True, encoding="latin-1")
    sys.stderr.write(explain(done.stderr))
    if done.returncode:
        sys.exit(1)
    return done.stdout


def read(options):
    """Return a file's text after the preprocessor, and its syntax tree."""
    source = run([*options.command, "-E", options.input])
    command = list(options.command)
    while "-include" in command:  # the text has those files already
        position = command.index("-include")
        del command[position:position + 2]
    # Without the line markers, clang gives each place as an offset into this text.
    text = LINE_MARKER.sub(lambda marker: " " * len(marker[0]), source)
    starts = [0] + [end.end() for end in re.finditer("\n", source)]
    for found in LONG.finditer(text):
        if found[1]:
            raise Unsupported("{}:{}: error: `{}` has 8 bytes only on the PS2. Use `long long`".format(
                *place(source, found.start()), found[1]))

    def explain(messages):
        return re.sub(r"^<stdin>:(\d+)", lambda m: "{}:{}".format(*place(source, starts[int(m[1]) - 1])), messages, flags=re.M)

    return source, json.loads(run([*command, *DUMP, "-"], text, explain))


def read_headers(options):
    """Return the files that a file includes, and its syntax tree, with each place as an offset into all of them."""
    tree = json.loads(run([*options.command, *DUMP, options.input]))
    files, starts, end, last = {}, {}, 0, None
    nodes = [tree]
    while nodes:
        node = nodes.pop()
        if isinstance(node, dict) and "offset" in node:
            last = node.get("file", last)  # clang only says it if it's another one than before
            if last not in files:
                files[last] = Path(last).read_text(encoding="latin-1")
                starts[last], end = end, end + len(files[last])
            node["offset"] += starts[last]
        nodes += reversed(list(node.values()) if isinstance(node, dict) else node if isinstance(node, list) else [])
    return files, tree


def write(path, text):
    """Write a file, unless it's the same already."""
    path = Path(path)
    if not path.is_file() or path.read_text(encoding="latin-1") != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="latin-1")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage=argparse.SUPPRESS)
    parser.add_argument("mode", choices=("code", "bridge", "view"))
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--number", type=int, default=0, choices=range(OWN_COUNT), metavar="N")
    parser.add_argument("--renames", metavar="FILE")
    parser.add_argument("--like-ps2", action="append", default=[], metavar="HEADER")
    parser.add_argument("--root", action="append", default=[], metavar="FOLDER")
    parser.add_argument("--symbols", metavar="FILE", help="the PS2's addresses of names, in lines like: name = 0x00100000;")
    parser.add_argument("--depfile", metavar="FILE", help="gets the names of the files that the output depends on")
    parser.add_argument("--clang", default="clang", metavar="PROGRAM", help="the compiler (default: %(default)s)")
    end = sys.argv.index("--") if "--" in sys.argv else len(sys.argv)
    options = parser.parse_args(sys.argv[1:end])
    options.command = [options.clang, *TARGET, *sys.argv[end + 1:]]
    sys.setrecursionlimit(20000)
    try:
        symbols = Symbols(options.symbols)
        if options.depfile:
            run([*options.command, "-E", "-M", "-MF", options.depfile, "-MT", options.output, options.input])
        if options.mode == "code":
            write(options.output, Translator(*read(options), symbols, options.number).translate())
        elif options.mode == "bridge":
            text, macros = Translator(*read(options), symbols, options.number).bridge(options.input, options.like_ps2)
            write(options.output, text)
            write(options.renames, macros)
        else:
            bridged = set(re.findall(r"#define (\w+)", Path(options.renames).read_text(encoding="latin-1")))
            output, roots, written = Path(options.output), [Path(root).resolve() for root in options.root], ""
            for file, text in View(*read_headers(options), symbols, bridged).translate().items():
                root = next((root for root in roots if Path(file).resolve().is_relative_to(root)), None)
                if root:
                    write(output.parent / Path(file).resolve().relative_to(root), f'#include "{output.name}"\n{text}')
                    written += text
            # All of them include this, and it's another one if any of them is. So a build system that only knows of
            # this one compiles what uses them again.
            write(output, f'// {zlib.crc32(written.encode("latin-1")):08X}\n#pragma once\n#include "ps2host/memory.h"\n')
    except Unsupported as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
