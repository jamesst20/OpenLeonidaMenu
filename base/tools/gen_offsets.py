#!/usr/bin/env python3
"""Turn the offsets files into C++.

Every game version has one JSON file in base/offsets and may have one in menu/offsets. This writes:

  ol_ids.hpp     a constant for every name: ol::natives::x, ol::addresses::x and ol::values::x from
                 the base, menu::natives::x, menu::addresses::x and menu::values::x from the menu
  ol_builds.hpp  the loader's tables: what each of them is in each game version

A name like entity_position becomes entityPosition. A base entry must exist in every base file, with
null when it is not known for that version and the core can do without it. A menu entry may be missing from some versions; the menu can ask with isKnown() and is told so while
building. A native may have null as its uid when only its address is known.

Usage: gen_offsets.py --base base/offsets --menu menu/offsets --out build/generated
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

VERSION = re.compile(r"\d{2}\.\d{3}\.\d{3}")
NAME = re.compile(r"[a-z][a-z0-9_]*")
# group in the file -> (C++ type, kind for the loader, key of the number)
GROUPS = {
    "natives": ("NativeId", "OffsetKind::Native", "address"),
    "addresses": ("AddressId", "OffsetKind::Address", "address"),
    "values": ("ValueId", "OffsetKind::Value", "value"),
}


class OffsetsError(Exception):
    pass


@dataclass
class Entry:
    area: str  # the namespace
    group: str
    name: str
    kind: str
    value: dict[str, int | None] = field(default_factory=dict)  # by game version; None: not known
    uid: int = 0

    @property
    def full_name(self) -> str:
        return f"{self.area}::{self.group}::{self.name}"


def camel_case(name: str) -> str:
    first, *others = name.split("_")
    return first + "".join(word.capitalize() for word in others)


def number(where: str, value) -> int:
    try:
        result = int(str(value), 0)
    except ValueError:
        raise OffsetsError(f"{where}: {value!r} is not a number") from None
    if not 0 <= result < 2**64 - 1:
        raise OffsetsError(f"{where}: {value!r} is out of range")
    return result


def load(folder: Path) -> dict[str, dict]:
    files = {}
    for path in sorted(folder.glob("*.json")):
        if not VERSION.fullmatch(path.stem):
            raise OffsetsError(f"{path}: name it after the game version, like 01.003.001.json")
        try:
            files[path.stem] = json.loads(path.read_text())
        except json.JSONDecodeError as error:
            raise OffsetsError(f"{path}: {error}") from None
    return files


def collect(files: dict[str, dict], area: str, folder: str) -> list[Entry]:
    entries: dict[str, Entry] = {}
    for version, data in files.items():
        for group, (_, kind, key) in GROUPS.items():
            for name, spec in data.get(group, {}).items():
                where = f"{folder}/{version}.json: {name}"
                if not NAME.fullmatch(name):
                    raise OffsetsError(f"{where}: use lowercase letters, digits and _")
                if spec is None and area == "ol" and group == "addresses":
                    entry = Entry(area, group, camel_case(name), kind)
                    entries.setdefault(entry.full_name, entry).value[version] = None
                    continue
                if not isinstance(spec, dict):
                    spec = {key: spec}
                if key not in spec:
                    raise OffsetsError(f"{where}: has no {key!r}")
                entry = Entry(area, group, camel_case(name), kind)
                entry = entries.setdefault(entry.full_name, entry)
                entry.value[version] = number(where, spec[key])
                if group == "natives":
                    if "uid" in spec and spec["uid"] is None:
                        continue  # not known, so the loader cannot check or search it
                    uid = number(where, spec.get("uid", 0))
                    if uid == 0:
                        raise OffsetsError(f"{where}: a native needs its uid")
                    if entry.uid not in (0, uid):
                        raise OffsetsError(f"{where}: the uid differs between game versions")
                    entry.uid = uid
    return list(entries.values())


def read(base_dir: Path, menu_dir: Path) -> tuple[dict[str, dict], list[Entry], list[str]]:
    """Returns the base files, all entries in id order, and warnings."""
    base = load(base_dir)
    menu = load(menu_dir)
    if not base:
        raise OffsetsError(f"{base_dir}: no offsets files")
    for version in menu:
        if version not in base:
            raise OffsetsError(f"menu/offsets/{version}.json: the base does not support this version")
    for version, data in base.items():
        for key in ("title_ids", "image_base"):
            if not data.get(key):
                raise OffsetsError(f"base/offsets/{version}.json: has no {key!r}")

    base_entries = collect(base, "ol", "base/offsets")
    menu_entries = collect(menu, "menu", "menu/offsets")
    warnings = []
    for version in base:
        missing = [e.full_name for e in base_entries if version not in e.value]
        if missing:
            raise OffsetsError(f"base/offsets/{version}.json: missing {', '.join(missing)}")
        missing = [e.full_name for e in menu_entries if version not in e.value]
        if missing:
            warnings.append(f"menu/offsets: not known for {version}: {', '.join(missing)}")
    return base, base_entries + menu_entries, warnings


def ids_header(entries: list[Entry]) -> str:
    lines = ["/* Generated by base/tools/gen_offsets.py. Do not edit. */", "#pragma once", ""]
    for area in ("ol", "menu"):
        for group, (type_name, _, _) in GROUPS.items():
            lines += [f"namespace {area}::{group} {{", ""]
            for index, entry in enumerate(entries, start=1):
                if (entry.area, entry.group) == (area, group):
                    lines.append(f"inline constexpr ol::{type_name} {entry.name} = {{{{{index}}}}};")
            lines += ["", f"}} // namespace {area}::{group}", ""]
    lines += [
        "namespace ol {",
        "",
        "/* Of all of them, and one for the empty entry. */",
        f"inline constexpr uint32_t offsetCount = {len(entries) + 1};",
        "",
        "} // namespace ol",
        "",
    ]
    return "\n".join(lines)


def builds_header(base: dict[str, dict], entries: list[Entry]) -> str:
    title_ids = sorted({title for data in base.values() for title in data["title_ids"]})
    lines = [
        "/* Generated by base/tools/gen_offsets.py. Do not edit. */",
        "#pragma once",
        "",
        '#include "ol_loader/builds.hpp"',
        "",
        "namespace ol::loader {",
        "",
        "const char *const titleIds[] = {" + ", ".join(f'"{t}"' for t in title_ids) + ", nullptr};",
        "",
        "static const OffsetEntry allEntries[offsetCount] = {",
        "    {},",
        *[f'    {{"{e.full_name}", {e.kind}, {e.uid:#x}ULL}},' for e in entries],
        "};",
        "",
    ]
    for version, data in base.items():
        titles = ", ".join(f'"{t}"' for t in data["title_ids"])
        lines.append(
            f"static const char *const titles_{version.replace('.', '_')}[] = {{{titles}, nullptr}};"
        )
    lines += ["", "static const Build allBuilds[] = {"]
    for version, data in base.items():
        lines += [
            "    {",
            f'        .version = "{version}",',
            f"        .titleIds = titles_{version.replace('.', '_')},",
            f"        .imageBase = {number(version, data['image_base']):#x}ULL,",
            "        .value = {",
            "            unknownOffset,",
        ]
        for entry in entries:
            known = entry.value.get(version)
            value = "unknownOffset" if known is None else f"{known:#x}ULL"
            lines.append(f"            {value}, /* {entry.full_name} */")
        lines += ["        },", "    },"]
    lines += [
        "};",
        "",
        "const List<const OffsetEntry> offsetEntries = allEntries;",
        "const List<const Build> builds = allBuilds;",
        "",
        "} // namespace ol::loader",
        "",
    ]
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--base", type=Path, required=True)
    parser.add_argument("--menu", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        base, entries, warnings = read(args.base, args.menu)
    except OffsetsError as error:
        sys.exit(f"error: {error}")
    for warning in warnings:
        print(f"warning: {warning}", file=sys.stderr)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "ol_ids.hpp").write_text(ids_header(entries))
    (args.out / "ol_builds.hpp").write_text(builds_header(base, entries))


if __name__ == "__main__":
    main()
