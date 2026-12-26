#!/usr/bin/env python3
"""Find the natives of the offsets files in a game version.

Prints every native named in the files with its address in the given eboot, ready to copy into the
JSON file of that version. With --all it also writes the uid and address of every native there is.

Usage: natives.py eboot.bin --offsets base/offsets menu/offsets [--all natives.json]
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from eboot import Eboot


def named_natives(folder: Path) -> dict[str, int]:
    named = {}
    for path in sorted(folder.glob("*.json")):
        for name, native in json.loads(path.read_text()).get("natives", {}).items():
            if native["uid"] is not None:
                named[name] = int(native["uid"], 0)
    return named


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("eboot", type=Path)
    parser.add_argument("--offsets", type=Path, nargs="+", required=True)
    parser.add_argument("--all", type=Path, metavar="FILE")
    args = parser.parse_args()

    try:
        natives = Eboot(args.eboot).natives()
    except ValueError as error:
        sys.exit(f"error: {error}")
    handler = {native.uid: native.handler for native in natives}
    print(f"{len(natives)} natives in {args.eboot}")

    for folder in args.offsets:
        print(f"\n{folder}:")
        for name, uid in named_natives(folder).items():
            if uid in handler:
                print(f'    "{name}": {{ "uid": "{uid:#x}", "address": "{handler[uid]:#x}" }}')
            else:
                print(f"    {name}: not in this version (uid {uid:#x})")

    if args.all:
        table = [{"uid": f"{n.uid:#018x}", "address": f"{n.handler:#x}", "size": n.size} for n in natives]
        args.all.write_text(json.dumps(table, indent=1))


if __name__ == "__main__":
    main()
