#!/usr/bin/env python3
"""Build a startup-logo auto-skip that follows the real input-skip branch."""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.v3.exe"
EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

HOOK_FILE = 0x0009F318
HOOK_VA = 0x0049FF18
HOOK_EXPECTED = bytes.fromhex("38 9D 8A 01 00 00")
CAVE_FILE = 0x00154835
CAVE_VA = 0x00555435
RETURN_VA = 0x0049FF1E
INPUT_SKIP_VA = 0x0049FFE2
CURRENT_QUEUE_ENTRY = 0x006975EC
STARTUP_PATH_POINTERS = (0x0056B898, 0x0056B8B4, 0x0056B8CC, 0x0056B8E8, 0x0056B904)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def build_cave() -> bytes:
    code = bytearray(b"\xA1" + struct.pack("<I", CURRENT_QUEUE_ENTRY))
    for path_pointer in STARTUP_PATH_POINTERS:
        code += b"\x3D" + struct.pack("<I", path_pointer)
        jump_va = CAVE_VA + len(code)
        code += b"\x0F\x84" + rel32(jump_va + 6, INPUT_SKIP_VA)
    code += HOOK_EXPECTED
    jump_va = CAVE_VA + len(code)
    code += b"\xE9" + rel32(jump_va + 5, RETURN_VA)
    return bytes(code)


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported Game.exe: {actual_hash}")

    output = bytearray(source)
    if bytes(output[HOOK_FILE : HOOK_FILE + 6]) != HOOK_EXPECTED:
        raise SystemExit("Hook guard failed")
    cave = build_cave()
    if bytes(output[CAVE_FILE : CAVE_FILE + len(cave)]) != b"\x00" * len(cave):
        raise SystemExit("Code-cave guard failed")

    output[CAVE_FILE : CAVE_FILE + len(cave)] = cave
    output[HOOK_FILE : HOOK_FILE + 6] = (
        b"\xE9" + rel32(HOOK_VA + 5, CAVE_VA) + b"\x90"
    )
    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Code cave: 0x{CAVE_VA:08X} ({len(cave)} bytes)")


if __name__ == "__main__":
    main()
