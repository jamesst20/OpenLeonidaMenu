#!/usr/bin/env python3
"""Keep menu/languages/english.toml complete, and tell what the other languages lack.

english.toml has every text of the menu, in the order of the pages. The texts come from two places: the pages,
which the test program goes through and lists, and the C++ sources, for messages and what is only on a page
now and then. What somebody changed in english.toml stays as it is.
"""

import argparse
import re
import sys
import unicodedata
from pathlib import Path

ENGLISH = "english"
SECTION = "texts"
BUTTONS = "buttons"  # the section for what the buttons do
MOST_PARTS = 9

HEADER = """\
# Every text of the menu, in the order of the pages. On the left is the text in the code, and on the right
# what the menu shows. `make texts` adds and removes lines here, and keeps what you change on the right.
#
# To translate the menu, copy this file: see base/docs/LANGUAGES.md.

"""

# --- Texts ----------------------------------------------------------------------------------------

NUMBER = re.compile(r"[0-9](?:[0-9]|[.,](?=[0-9]))*")
LETTER = re.compile(r"[A-Za-z_]")
PART = re.compile(r"\{[1-9]\}")
COUNT = re.compile(r" \(\{1\}\)$")
NO_WORDS = re.compile(r"[LR][1-3]|x[0-9.]+|0x|[a-z0-9]+(_[a-z0-9]+)+")


def key_of(text):
    """The text with {1} for a number that stands alone, as in core/text_key.hpp."""
    if PART.search(text):
        return text
    out, place, count = "", 0, 0
    while place < len(text):
        number = NUMBER.match(text, place)
        if not number:
            out += text[place]
            place += 1
            continue
        alone = not LETTER.match(out[-1:]) and not LETTER.match(text, number.end())
        if alone and count < MOST_PARTS:
            count += 1
            out += f"{{{count}}}"
        else:
            out += number[0]
        place = number.end()
    return out


def id_of(title):
    """The name of the section for a page, as writeNameAsId() in core/row_id.hpp."""
    plain = unicodedata.normalize("NFD", title).encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "_", plain).strip("_")


def is_text(text):
    """Whether there is anything to translate, unlike in "%", "{1} / {2}", "R3" and names of effects."""
    return re.search(r"[A-Za-z]", PART.sub("", text)) is not None and not NO_WORDS.fullmatch(text)


# --- The sources ----------------------------------------------------------------------------------

TOKEN = re.compile(
    r"""(?P<comment>//[^\n]*|/\*.*?\*/)
    |(?P<directive>^[ \t]*\#(?:\\\n|[^\n])*)
    |(?P<text>(?:u8)?"(?:\\.|[^"\\\n])*")
    |(?P<letter>'(?:\\.|[^'\\\n])+')
    |(?P<word>[A-Za-z_][A-Za-z_0-9]*)
    |(?P<number>[0-9](?:'?[0-9A-Za-z.])*)
    |(?P<sign>->|::|[^\s])""",
    re.VERBOSE | re.DOTALL | re.MULTILINE,
)

ESCAPE = re.compile(r"\\(?:x[0-9A-Fa-f]{1,2}|u[0-9A-Fa-f]{4}|[0-7]{1,3}|.)")
ESCAPES = {"n": "\n", "t": "\t", "r": "\r"}

# In a file with this comment, what is in a table is no text of the menu, such as the names of vehicles.
SAME_EVERYWHERE = re.compile(r"The (names|texts) here are the same in every language\.")

# A text that starts like a sentence or a label counts everywhere but here.
NO_TEXTS = {"Name", "static_assert", "log", "hashOf", "textKeyOf", "asm", "create"}
# These take one that may look like anything, as which argument.
ROWS = ["Section", "Note", "Action", "Toggle", "Number", "Choice", "Submenu", "Info", "ColorPicker"]
MESSAGES = ["showHelp", "showNotice", "showProblem", "showProblemNotice", "Message", "typeText"]
WRITERS = ["write", "MenuText", "RowText", "shownText", "addBar", "about", "named"]
TAKES = {name: {0} for name in ROWS + MESSAGES + WRITERS} | {"ask": {0, 1}, "disabledWhile": {1}}
# The fields of structs that are always one.
FIELDS = {"title", "label", "action", "explanation", "unit"}


def unescaped(literal):
    def one(match):
        code = match[0][1:]
        if code[0] == "x":
            return chr(int(code[1:], 16))
        if code[0] == "u":
            return chr(int(code[1:], 16))
        return chr(int(code, 8)) if code[0] in "01234567" else ESCAPES.get(code, code)

    return ESCAPE.sub(one, literal[literal.index('"') + 1 : -1])


class Bracket:
    """An open bracket, with what stands before it."""

    def __init__(self, sign, name, parent):
        self.sign = sign
        self.name = name
        self.parent = parent
        self.argument = 0
        self.field = None

    def takes_text(self):
        """Whether the argument here is one. {"{1} is gone", name} is what the braces are given to."""
        if self.field:
            return self.field in FIELDS
        if self.name in TAKES:
            return self.argument in TAKES[self.name]
        return (
            self.sign == "{"
            and not self.name
            and self.argument == 0
            and self.parent
            and self.parent.takes_text()
        )

    def has_no_texts(self):
        return self.name in NO_TEXTS or (self.parent is not None and self.parent.has_no_texts())


def looks_like_text(text):
    return (
        re.match(r"([A-Z]|[0-9]+ |\{[1-9]\})[^_/\\=<>\[\]]*$", text.replace(" / ", " ")) is not None
        and re.search("[a-z]", text) is not None
        and not re.fullmatch(r"([A-Z][a-z]+){2,}", text)
    )


def texts_in(source):
    """The texts of the menu in a C++ file, in their order."""
    found = []
    has_names = SAME_EVERYWHERE.search(source) is not None
    is_list = False  # in `const char *const names[] = {...}`
    top = Bracket("", "", None)
    now = top
    before = []  # the last tokens
    adjacent = None

    for match in TOKEN.finditer(source):
        kind, token = match.lastgroup, match[0]
        if kind in ("comment", "directive"):
            continue
        if kind == "text":
            text = unescaped(token)
            if adjacent is not None:
                adjacent[0] += text
                continue
            adjacent = [text]
            if now.takes_text():
                found.append((adjacent, False))
            elif not now.has_no_texts() and (not has_names or is_list):
                found.append((adjacent, True))
            continue
        adjacent = None
        if token in "({[":
            now = Bracket(token, name_before(before) if token != "[" else "", now)
        elif token in ")}]":
            now = now.parent or top
        elif token == ",":
            now.argument += 1
            now.field = None
        elif token == ";":
            now.field = None
            is_list = False
        elif token == "=" and len(before) >= 2:
            if before[-2] == ".":
                now.field = before[-1]
            else:
                is_list = holds_texts(before)
        before.append(token)
        del before[:-24]
    return [text[0] for text, needs_look in found if not needs_look or looks_like_text(text[0])]


def name_before(before):
    """The name of what is called, without what stands between < and >."""
    place = len(before) - 1
    if place >= 0 and before[place] == ">":
        depth = 0
        while place >= 0:
            depth += {">": 1, "<": -1}.get(before[place], 0)
            place -= 1
            if depth == 0:
                break
    if (
        place < 0
        or not re.match(r"[A-Za-z_]\w*$", before[place])
        or before[place] in ("return", "if", "switch", "else")
    ):
        return ""
    name = before[place]
    # Message text("..."), also without a type that is known here
    if place > 0 and before[place - 1] in TAKES and name not in TAKES:
        return before[place - 1]
    return name


def holds_texts(before):
    """Whether `const char *name =` or `const char *const names[] =` comes before."""
    place = len(before) - 1
    while place >= 0 and before[place] in ("]", "[") or (place >= 0 and before[place][0].isdigit()):
        place -= 1
    start = before[max(0, place - 5) : place]
    return start[-3:] == ["const", "char", "*"] or start[-4:] == ["const", "char", "*", "const"]


# --- All texts ------------------------------------------------------------------------------------


class Texts:
    """The texts of the menu, each once, below the heading of where it comes first."""

    def __init__(self):
        self.groups = {}  # from the heading to its texts
        self.keys = set()
        self.sections = {BUTTONS}  # a page has the id of its title

    def add(self, heading, text):
        key = key_of(text)
        if not is_text(key):
            return
        if key not in self.keys:
            self.keys.add(key)
            self.sections.add(id_of(key))
            self.groups.setdefault(heading, []).append(key)

    def add_pages(self, listing):
        """What the test program writes: the way to a page, and a text on it."""
        for line in listing.splitlines():
            way, text = line.split("\t", 1)
            self.add(way, COUNT.sub("", key_of(text)))  # the menu finds "Boats (12)" by "Boats", too

    def add_sources(self, root, folders):
        for folder in folders:
            for path in sorted((root / folder).rglob("*.[ch]pp")):
                if "tests" in path.parts:
                    continue
                name = path.relative_to(root).as_posix()
                for text in texts_in(path.read_text(encoding="utf-8")):
                    self.add(f"In {name}", text)

    def has(self, section, key):
        """Whether a language can use the text there."""
        return key in self.keys and (section == "" or section in self.sections)


# --- The files ------------------------------------------------------------------------------------


QUOTED = r""""(?:\\.|[^"\\])*"|'[^']*'"""
ENTRY = re.compile(rf"\s*({QUOTED}|[\w-]+)\s*=\s*({QUOTED})\s*(?:#.*)?")
HEADING = re.compile(rf"\s*\[\s*{SECTION}(?:\.([\w-]+))?\s*\]\s*(?:#.*)?")


def unquoted(text):
    if text[0] == '"':
        return re.sub(r"\\(.)", r"\1", text[1:-1])
    return text[1:-1] if text[0] == "'" else text


class Language:
    """A language file. What it cannot read is left out, as gen_languages.cpp tells what is wrong with it."""

    def __init__(self, path):
        self.path = path
        self.name = path.stem.capitalize()
        self.sections = {"": {}}
        section = None
        for line in path.read_text(encoding="utf-8").splitlines() if path.exists() else []:
            if heading := HEADING.fullmatch(line):
                section = heading[1] or ""
                self.sections.setdefault(section, {})
            elif entry := ENTRY.fullmatch(line):
                key, value = (unquoted(part) for part in entry.groups())
                if section is not None:
                    self.sections[section][key] = value
                elif key == "name":
                    self.name = value

    def entries(self):
        for section, texts in self.sections.items():
            for key, value in texts.items():
                yield section, key, value


def quoted(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def line_of(key, value):
    return f"{quoted(key)} = {quoted(value)}\n"


def english_file(texts, old):
    """All texts, each with what the old file says for it."""
    out = HEADER + f"name = {quoted(old.name)}\n\n[{SECTION}]\n"
    kept = old.sections[""]
    for heading, keys in texts.groups.items():
        out += f"\n# {heading}\n"
        out += "".join(line_of(key, kept.get(key, key)) for key in keys)
    for section, entries in sorted(old.sections.items()):
        alive = [key for key in entries if texts.has(section, key)]
        if section and alive:
            out += f"\n[{SECTION}.{section}]\n" + "".join(line_of(key, entries[key]) for key in alive)
    return out


def dead_in(texts, language):
    return [
        (section, key, value) for section, key, value in language.entries() if not texts.has(section, key)
    ]


def missing_in(texts, language):
    have = {key for section, key, value in language.entries() if value and section == ""}
    return {
        heading: lines
        for heading, keys in texts.groups.items()
        if (lines := [k for k in keys if k not in have])
    }


def place_of(section, key):
    return quoted(key) + (f" in [{SECTION}.{section}]" if section else "")


def report(texts, language):
    lost = sum(len(keys) for keys in missing_in(texts, language).values())
    dead = dead_in(texts, language)
    lines = [f"{language.path.name}: {lost} of {len(texts.keys)} texts are missing, {len(dead)} are not used"]
    lines += [f"    not used: {place_of(section, key)}" for section, key, _ in dead]
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    ap.add_argument("listing", type=Path, help="what the test program writes about the pages")
    ap.add_argument("--root", type=Path, default=Path())
    ap.add_argument("--languages", type=Path, default=Path("menu/languages"))
    ap.add_argument(
        "--check", action="store_true", help="change nothing, and fail when english.toml is outdated"
    )
    ap.add_argument(
        "--missing", metavar="LANGUAGE", help="write what this language lacks, to paste into its file"
    )
    args = ap.parse_args()

    texts = Texts()
    texts.add_pages(args.listing.read_text(encoding="utf-8"))
    texts.add_sources(args.root, ["menu", "base/core/src", "base/core/include", "base/include"])
    folder = args.root / args.languages

    if args.missing:
        for heading, keys in missing_in(texts, Language(folder / f"{args.missing}.toml")).items():
            print(f"\n# {heading}")
            print("".join(line_of(key, "") for key in keys), end="")
        return 0

    english = Language(folder / f"{ENGLISH}.toml")
    wanted = english_file(texts, english)
    is_outdated = not english.path.exists() or english.path.read_text(encoding="utf-8") != wanted
    if args.check:
        if is_outdated:
            print(
                f"{english.path} does not have the texts of the code any more: run `make texts`",
                file=sys.stderr,
            )
        return 1 if is_outdated else 0

    for section, key, value in dead_in(texts, english):
        if key != value:
            print(
                f"{english.path.name}: gone with its own wording: {place_of(section, key)} = {quoted(value)}"
            )
    folder.mkdir(parents=True, exist_ok=True)
    english.path.write_text(wanted, encoding="utf-8")
    print(f"{english.path.name}: {len(texts.keys)} texts{', updated' if is_outdated else ''}")
    for path in sorted(folder.glob("*.toml")):
        if path != english.path:
            print(report(texts, Language(path)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
