"""Reads a decrypted eboot.bin of the game and finds its script natives.

The game has no table from native to handler, so handlers are recognized by their code. Each one
starts by testing the sign of the argument count and, when it is negative, writes a 64-bit constant
into the first argument. That constant is different for every native and the same in every game
version, so it serves as the native's identity: its uid.
"""

from __future__ import annotations

import bisect
import re
import struct
from dataclasses import dataclass
from pathlib import Path

IMAGE_BASE = 0x400000  # the headers count from 0, the game runs from here

PT_LOAD = 1
PT_SCE_RELRO = 0x61000010
PT_GNU_EH_FRAME = 0x6474E550
PF_X = 1
ENTRY_HAS_SEGMENT = 0x800


@dataclass
class Segment:
    start: int
    end: int
    offset: int  # in the file
    code: bool


@dataclass
class Native:
    uid: int
    handler: int
    size: int


class Eboot:
    def __init__(self, path: Path):
        self.data = path.read_bytes()
        elf = self.data.find(b"\x7fELF")
        if elf < 0:
            raise ValueError(f"{path}: has no ELF header; is it a decrypted eboot.bin?")
        table = struct.unpack_from("<Q", self.data, elf + 0x20)[0]
        count = struct.unpack_from("<H", self.data, elf + 0x38)[0]
        headers = [struct.unpack_from("<IIQQQQQQ", self.data, elf + table + i * 56) for i in range(count)]
        unwind = [h[3] + IMAGE_BASE for h in headers if h[0] == PT_GNU_EH_FRAME]
        if not unwind:
            raise ValueError(f"{path}: has no function table")
        self.eh_frame_hdr = unwind[0]
        self.segments = self._segments(elf, headers)

    def _segments(self, elf: int, headers: list[tuple]) -> list[Segment]:
        """The parts that are loaded. In a SELF their place in the file comes from its own table."""
        offsets = {}
        if elf == 0:
            offsets = {i: h[2] for i, h in enumerate(headers)}
        else:
            for i in range(struct.unpack_from("<H", self.data, 0x18)[0]):
                props, offset = struct.unpack_from("<QQ", self.data, 0x20 + i * 32)
                if props & ENTRY_HAS_SEGMENT:
                    offsets[(props >> 20) & 0xFFF] = offset
        segments = []
        for i, (kind, flags, _, address, _, size, _, _) in enumerate(headers):
            if kind in (PT_LOAD, PT_SCE_RELRO) and size and i in offsets:
                start = address + IMAGE_BASE
                segments.append(Segment(start, start + size, offsets[i], bool(flags & PF_X)))
        return sorted(segments, key=lambda s: s.start)

    def read(self, address: int, size: int) -> bytes:
        for s in self.segments:
            if s.start <= address < s.end:
                at = s.offset + address - s.start
                return self.data[at : at + min(size, s.end - address)]
        raise ValueError(f"{address:#x} is not in the file")

    def code(self) -> tuple[int, bytes]:
        for s in self.segments:
            if s.code:
                return s.start, self.read(s.start, s.end - s.start)
        raise ValueError("no code segment")

    def functions(self) -> list[tuple[int, int]]:
        """(start, size) of every function, from the table used to unwind the stack."""
        base = self.eh_frame_hdr
        head = self.read(base, 12)
        if (head[0], head[2], head[3]) != (1, 0x03, 0x3B):
            raise ValueError(f"unknown function table format {head[:4].hex()}")
        count = struct.unpack_from("<I", head, 8)[0]
        table = self.read(base + 12, count * 8)
        found = []
        for start, record in struct.iter_unpack("<ii", table):
            size = struct.unpack("<i", self.read(base + record + 12, 4))[0]
            found.append((base + start, size))
        return sorted(found)

    def natives(self) -> list[Native]:
        functions = self.functions()
        starts = [start for start, _ in functions]
        code_start, code = self.code()
        found = {}
        for match in re.finditer(rb"\x83\x7f\x10\x00", code):  # cmp dword [rdi+0x10], 0
            index = bisect.bisect_right(starts, code_start + match.start()) - 1
            if index < 0:
                continue
            start, size = functions[index]
            if code_start + match.start() - start > 0x60:
                continue
            target = _negative_branch(code, match.end())
            error = _ERROR_PATH.match(code, target) if target is not None else None
            if error:
                found[start] = Native(struct.unpack("<Q", error.group(1))[0], start, size)
        return [found[start] for start in sorted(found)]


_ERROR_PATH = re.compile(
    rb"[\x48\x49]\x8b(?:\x04\x24|[\x40-\x7f].|[\x00-\x3f])"  # mov rax, [ctx]
    rb"\x48\xb9(.{8})"  # movabs rcx, uid
    rb"(?:\x48\x8b\x00)?"  # mov rax, [rax]
    rb"\x48\x89\x08",  # mov [rax], rcx
    re.S,
)


def _negative_branch(code: bytes, at: int) -> int | None:
    """Where the `js` after the compare goes, looking past a few register moves."""
    for _ in range(4):
        b = code[at : at + 6]
        if len(b) < 6:
            return None
        if b[0] == 0x78:
            return at + 2 + struct.unpack_from("<b", b, 1)[0]
        if b[:2] == b"\x0f\x88":
            return at + 6 + struct.unpack_from("<i", b, 2)[0]
        if b[0] not in (0x48, 0x49, 0x4C, 0x4D) or b[1] != 0x89:
            return None
        if b[2] >= 0xC0:  # mov reg, reg
            at += 3
        elif b[2] & 0xC7 == 0x45:  # mov [rbp+n], reg
            at += 4
        else:
            return None
    return None
