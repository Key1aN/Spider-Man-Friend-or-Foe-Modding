#!/usr/bin/env python3
"""Print the retail AI behavior-description table and adjacent code pointers."""

import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mods" / "playable-mysterio" / "research_deps"))

import pefile


path = pathlib.Path(sys.argv[1])
data = path.read_bytes()
pe = pefile.PE(data=data, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase


def dword(va):
    offset = pe.get_offset_from_rva(va - base)
    return struct.unpack_from("<I", data, offset)[0]


def ascii_string(va):
    try:
        offset = pe.get_offset_from_rva(va - base)
    except pefile.PEFormatError:
        return None
    end = data.find(b"\0", offset, offset + 256)
    if end < 0:
        return None
    raw = data[offset:end]
    try:
        value = raw.decode("ascii")
    except UnicodeDecodeError:
        return None
    return value if value and all(0x20 <= ord(c) < 0x7f for c in value) else None


for address in range(0x0058A700, 0x0058AA80, 4):
    value = dword(address)
    string = ascii_string(value)
    if string is not None:
        print(f"0x{address:08X} -> 0x{value:08X} {string}")
    elif 0x00401000 <= value <= 0x00555000:
        print(f"0x{address:08X} -> 0x{value:08X} CODE")
