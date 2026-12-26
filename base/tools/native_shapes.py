#!/usr/bin/env python3
"""List how every native uses its arguments and result, to tell unnamed natives apart.

For each native, by uid: which argument slots it reads and whether as a float, whether it returns
something and whether that is a vector, and which global data it touches. Natives that share a
global usually belong together.

This follows the context pointer through the code. It is a guess to shortlist natives with, not a
proof: confirm one by reading its handler and calling it.

Usage: native_shapes.py eboot.bin out.json   (needs capstone)
"""

from __future__ import annotations

import argparse
import collections
import json
import sys
from pathlib import Path

from eboot import Eboot

try:
    from capstone import CS_AC_READ, CS_ARCH_X86, CS_MODE_64, CS_OP_MEM, CS_OP_REG, Cs
except ImportError:
    sys.exit("error: needs capstone (pip install capstone)")

CALLEE_SAVED = {"rbx", "rbp", "r12", "r13", "r14", "r15"}
CTX_ARGS_OFF = 0
CTX_RET_OFF = 8
CTX_COUNT_OFF = 0x10
FLOAT_MNEMONICS = {"movss", "vmovss", "movsd", "vmovsd", "cvtss2sd", "cvttss2si", "cvtsi2ss"}
MAX_GLOBALS = 24


class Signature:
    def __init__(self):
        self.arg_loads = {}  # slot -> {"width", "float"}
        self.returns = False
        self.return_float = False
        self.return_vector = False
        self.return_slots = set()
        self.reads_count = False
        self.globals = set()  # data addresses the handler touches (a subsystem fingerprint)

    def note_arg(self, off, width, is_float):
        if off < 0 or off % 8 != 0:
            return
        slot = off // 8
        prev = self.arg_loads.get(slot)
        if not prev:
            self.arg_loads[slot] = {"width": width, "float": is_float}
        else:
            prev["float"] = prev["float"] or is_float
            prev["width"] = max(prev["width"], width)

    def as_dict(self):
        slots = sorted(self.arg_loads)
        return {
            "arg_count": (slots[-1] + 1) if slots else 0,
            "args": [{"slot": s, **self.arg_loads[s]} for s in slots],
            "returns": self.returns,
            "return_float": self.return_float,
            "return_vector": self.return_vector or len(self.return_slots) > 1,
            "reads_arg_count": self.reads_count,
            "globals": [f"{g:#x}" for g in sorted(self.globals)[:MAX_GLOBALS]],
        }


def analyse(md, code, start, data_start):
    """Build a Signature from a handler's disassembly."""
    sig = Signature()
    ctx = {"rdi"}  # registers holding the context pointer
    args = set()  # registers holding ctx->args
    ret = set()  # registers holding ctx->ret
    for ins in md.disasm(code, start):
        mnem = ins.mnemonic
        is_float = mnem in FLOAT_MNEMONICS
        ops = ins.operands

        for op in ops:
            if op.type != CS_OP_MEM or not op.mem.base:
                continue
            base = ins.reg_name(op.mem.base)
            disp = op.mem.disp
            reads = bool(op.access & CS_AC_READ)
            if base in args and reads:
                # Args are inputs: count reads only, not the error path's args[0] = uid write.
                sig.note_arg(disp, op.size, is_float)
            elif base in ctx and disp == CTX_COUNT_OFF and reads:
                sig.reads_count = True
            elif base in ret:
                # ctx->ret is only ever the output store target. capstone misreports AVX stores as
                # reads, so the access flag is not trusted here.
                sig.returns = True
                sig.return_float = sig.return_float or is_float
                if op.size >= 16:
                    sig.return_vector = True
                if disp % 4 == 0:
                    sig.return_slots.add(disp)
            elif base == "rip":
                target = ins.address + ins.size + disp
                if target >= data_start:
                    sig.globals.add(target)

        if mnem == "mov" and len(ops) == 2:
            dst = ops[0]
            src = ops[1]
            if dst.type == CS_OP_REG:
                name = ins.reg_name(dst.reg)
                ctx.discard(name)
                args.discard(name)
                ret.discard(name)
                if src.type == CS_OP_REG and ins.reg_name(src.reg) in ctx:
                    ctx.add(name)
                elif src.type == CS_OP_MEM and src.mem.base and ins.reg_name(src.mem.base) in ctx:
                    if src.mem.disp == CTX_ARGS_OFF:
                        args.add(name)
                    elif src.mem.disp == CTX_RET_OFF:
                        ret.add(name)

        if mnem.startswith("call") or mnem.startswith("jmp"):
            ctx &= CALLEE_SAVED
            args &= CALLEE_SAVED
            ret &= CALLEE_SAVED
    return sig


def drop_common_globals(table):
    """Data that many natives touch, such as their common lock, says nothing about one of them."""
    uses = collections.Counter(g for shape in table.values() for g in shape["globals"])
    for shape in table.values():
        shape["globals"] = [g for g in shape["globals"] if uses[g] <= len(table) // 10]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("eboot", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()

    eboot = Eboot(args.eboot)
    code_start, code = eboot.code()
    data_start = code_start + len(code)
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    md.detail = True

    table = {}
    for native in eboot.natives():
        body = eboot.read(native.handler, native.size)
        shape = analyse(md, body, native.handler, data_start).as_dict()
        table[f"{native.uid:#018x}"] = {"address": f"{native.handler:#x}", **shape}
    drop_common_globals(table)
    args.out.write_text(json.dumps(table, indent=1))
    print(f"{len(table)} natives -> {args.out}")


if __name__ == "__main__":
    main()
