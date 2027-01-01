#!/usr/bin/env python3
"""Pack the companion of the menu for the loader: its size in 8 bytes, then the program as zlib data.

Usage: pack_companion.py <companion.elf> <file to write>
"""

import sys
import zlib
from pathlib import Path


def pack(program: bytes) -> bytes:
    return len(program).to_bytes(8, "little") + zlib.compress(program, 9)


def main() -> None:
    program = Path(sys.argv[1]).read_bytes()
    if not program.startswith(b"\x7fELF"):
        sys.exit(f"error: {sys.argv[1]} is not an ELF file")
    Path(sys.argv[2]).write_bytes(pack(program))


if __name__ == "__main__":
    main()
