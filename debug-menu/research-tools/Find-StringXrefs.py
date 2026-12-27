#!/usr/bin/env python3
import argparse
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEPS = ROOT / "mods" / "playable-mysterio" / "research_deps"
sys.path.insert(0, str(DEPS))

import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import X86_OP_IMM, X86_OP_MEM


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("exe", type=pathlib.Path)
    parser.add_argument("text")
    args = parser.parse_args()

    data = args.exe.read_bytes()
    pe = pefile.PE(data=data, fast_load=True)
    image_base = pe.OPTIONAL_HEADER.ImageBase
    needle = args.text.encode("ascii") + b"\0"
    offsets = []
    start = 0
    while True:
        found = data.find(needle, start)
        if found < 0:
            break
        offsets.append(found)
        start = found + 1

    targets = set()
    for offset in offsets:
        rva = pe.get_rva_from_offset(offset)
        va = image_base + rva
        targets.add(va)
        print(f"string file=0x{offset:X} rva=0x{rva:X} va=0x{va:08X}")

    for target in list(targets):
        packed = target.to_bytes(4, "little")
        start = 0
        while True:
            found = data.find(packed, start)
            if found < 0:
                break
            try:
                pointer_va = image_base + pe.get_rva_from_offset(found)
                targets.add(pointer_va)
                print(f"pointer file=0x{found:X} va=0x{pointer_va:08X} -> 0x{target:08X}")
            except pefile.PEFormatError:
                pass
            start = found + 1

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True
    md.skipdata = True
    for section in pe.sections:
        if not (section.Characteristics & 0x20000000):
            continue
        code = section.get_data()
        base = image_base + section.VirtualAddress
        for insn in md.disasm(code, base):
            if insn.id == 0:
                continue
            hits = set()
            for operand in insn.operands:
                if operand.type == X86_OP_IMM and operand.imm in targets:
                    hits.add(operand.imm)
                elif operand.type == X86_OP_MEM and operand.mem.base == 0 and operand.mem.index == 0 and operand.mem.disp in targets:
                    hits.add(operand.mem.disp)
            for hit in sorted(hits):
                print(f"xref 0x{insn.address:08X}: {insn.mnemonic} {insn.op_str} -> 0x{hit:08X}")


if __name__ == "__main__":
    main()
