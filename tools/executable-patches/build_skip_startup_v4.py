#!/usr/bin/env python3
"""Build the complete startup-skip candidate for the supported retail build.

V4 keeps v3's exact-path Bink auto-skip and also completes the two engine-driven
front-end splash classes through their existing finish functions.
"""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.v4.exe"
EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

BINK_HOOK_FILE = 0x0009F318
BINK_HOOK_VA = 0x0049FF18
BINK_HOOK_EXPECTED = bytes.fromhex("38 9D 8A 01 00 00")
CAVE_FILE = 0x00154835
CAVE_VA = 0x00555435
BINK_RETURN_VA = 0x0049FF1E
BINK_INPUT_SKIP_VA = 0x0049FFE2
CURRENT_QUEUE_ENTRY = 0x006975EC
STARTUP_PATH_POINTERS = (0x0056B898, 0x0056B8B4, 0x0056B8CC, 0x0056B8E8, 0x0056B904)

# Engine-driven FEN splash update functions.
COLUMBIA_UPDATE_FILE = 0x000A67FA
COLUMBIA_UPDATE_VA = 0x004A73FA
COLUMBIA_EXPECTED = bytes.fromhex("F3 0F 10 44 24 04 56 8B F1")

MERCH_UPDATE_FILE = 0x000A68C9
MERCH_UPDATE_VA = 0x004A74C9
MERCH_EXPECTED = bytes.fromhex("F3 0F 10 44 24 04 56 8B F1")

FINISH_SCREEN_VA = 0x00497932  # expects this in ESI
FINISH_MERCH_VA = 0x004A752D   # expects this in EAX; preserves setup side effects


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def bink_cave() -> bytes:
    code = bytearray(b"\xA1" + struct.pack("<I", CURRENT_QUEUE_ENTRY))
    for path_pointer in STARTUP_PATH_POINTERS:
        code += b"\x3D" + struct.pack("<I", path_pointer)
        jump_va = CAVE_VA + len(code)
        code += b"\x0F\x84" + rel32(jump_va + 6, BINK_INPUT_SKIP_VA)
    code += BINK_HOOK_EXPECTED
    jump_va = CAVE_VA + len(code)
    code += b"\xE9" + rel32(jump_va + 5, BINK_RETURN_VA)
    return bytes(code)


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported Game.exe: {actual_hash}")
    output = bytearray(source)

    if bytes(output[BINK_HOOK_FILE : BINK_HOOK_FILE + 6]) != BINK_HOOK_EXPECTED:
        raise SystemExit("Bink hook guard failed")
    cave = bink_cave()
    if bytes(output[CAVE_FILE : CAVE_FILE + len(cave)]) != b"\x00" * len(cave):
        raise SystemExit("Code-cave guard failed")
    output[CAVE_FILE : CAVE_FILE + len(cave)] = cave
    output[BINK_HOOK_FILE : BINK_HOOK_FILE + 6] = (
        b"\xE9" + rel32(BINK_HOOK_VA + 5, CAVE_VA) + b"\x90"
    )

    if bytes(output[COLUMBIA_UPDATE_FILE : COLUMBIA_UPDATE_FILE + 9]) != COLUMBIA_EXPECTED:
        raise SystemExit("Columbia splash guard failed")
    # push esi; mov esi,ecx; call FinishScreen; pop esi; ret 4
    columbia = bytearray(bytes.fromhex("56 8B F1 E8"))
    columbia += rel32(COLUMBIA_UPDATE_VA + 8, FINISH_SCREEN_VA)
    columbia += bytes.fromhex("5E C2 04 00")
    output[COLUMBIA_UPDATE_FILE : COLUMBIA_UPDATE_FILE + len(columbia)] = columbia

    if bytes(output[MERCH_UPDATE_FILE : MERCH_UPDATE_FILE + 9]) != MERCH_EXPECTED:
        raise SystemExit("Merchandise splash guard failed")
    # mov eax,ecx; call FinishMerch; ret 4
    merch = bytearray(bytes.fromhex("8B C1 E8"))
    merch += rel32(MERCH_UPDATE_VA + 7, FINISH_MERCH_VA)
    merch += bytes.fromhex("C2 04 00")
    output[MERCH_UPDATE_FILE : MERCH_UPDATE_FILE + len(merch)] = merch

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Bink cave: 0x{CAVE_VA:08X} ({len(cave)} bytes)")
    print("Engine splashes patched: 2")


if __name__ == "__main__":
    main()
