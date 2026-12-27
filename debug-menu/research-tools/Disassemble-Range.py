#!/usr/bin/env python3
import argparse
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mods" / "playable-mysterio" / "research_deps"))
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

parser = argparse.ArgumentParser()
parser.add_argument("exe", type=pathlib.Path)
parser.add_argument("address", type=lambda x: int(x, 0))
parser.add_argument("--before", type=lambda x: int(x, 0), default=0x80)
parser.add_argument("--size", type=lambda x: int(x, 0), default=0x180)
args = parser.parse_args()

data = args.exe.read_bytes()
pe = pefile.PE(data=data, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
start = args.address - args.before
offset = pe.get_offset_from_rva(start - base)
blob = data[offset:offset + args.size]
md = Cs(CS_ARCH_X86, CS_MODE_32)
for insn in md.disasm(blob, start):
    marker = "=>" if insn.address <= args.address < insn.address + insn.size else "  "
    print(f"{marker} {insn.address:08X}  {insn.bytes.hex(' '):<30} {insn.mnemonic:<8} {insn.op_str}")
