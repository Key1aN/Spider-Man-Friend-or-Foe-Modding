#!/usr/bin/env python3
"""Build the complete startup bypass for the supported retail executable.

V8 preserves v3's exact-path Bink auto-skip, treats the legal timer as expired
while retaining its retail readiness guard, and prevents construction of the
two later FEN screens: Columbia (60) and merchandise (61).
"""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.v8.exe"
EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

BINK_HOOK_FILE = 0x0009F318
BINK_HOOK_VA = 0x0049FF18
BINK_HOOK_EXPECTED = bytes.fromhex("38 9D 8A 01 00 00")
BINK_CAVE_FILE = 0x00154835
BINK_CAVE_VA = 0x00555435
BINK_RETURN_VA = 0x0049FF1E
BINK_INPUT_SKIP_VA = 0x0049FFE2
CURRENT_QUEUE_ENTRY = 0x006975EC
STARTUP_PATH_POINTERS = (0x0056B898, 0x0056B8B4, 0x0056B8CC, 0x0056B8E8, 0x0056B904)

SCREEN_HOOK_FILE = 0x000D852D
SCREEN_HOOK_VA = 0x004D912D
SCREEN_HOOK_EXPECTED = bytes.fromhex("E8 CD CE 00 00")
SCREEN_CAVE_FILE = 0x00154890
SCREEN_CAVE_VA = 0x00555490
SCREEN_RETURN_VA = 0x004D9132
CREATE_SCREEN_VA = 0x004E5FFF
SKIPPED_SCREEN_IDS = (60, 61)

LEGAL_TIMER_BRANCH_FILE = 0x0009DF99
LEGAL_TIMER_BRANCH_EXPECTED = bytes.fromhex("73 2D")


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def bink_cave() -> bytes:
    code = bytearray(b"\xA1" + struct.pack("<I", CURRENT_QUEUE_ENTRY))
    for path_pointer in STARTUP_PATH_POINTERS:
        code += b"\x3D" + struct.pack("<I", path_pointer)
        jump_va = BINK_CAVE_VA + len(code)
        code += b"\x0F\x84" + rel32(jump_va + 6, BINK_INPUT_SKIP_VA)
    code += BINK_HOOK_EXPECTED
    jump_va = BINK_CAVE_VA + len(code)
    code += b"\xE9" + rel32(jump_va + 5, BINK_RETURN_VA)
    return bytes(code)


def screen_cave() -> bytes:
    code = bytearray()
    jump_fixups: list[int] = []
    for screen_id in SKIPPED_SCREEN_IDS:
        code += bytes.fromhex("81 3C 24") + struct.pack("<I", screen_id)
        code += bytes.fromhex("0F 84")
        jump_fixups.append(len(code))
        code += b"\x00\x00\x00\x00"

    call_va = SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + rel32(call_va + 5, CREATE_SCREEN_VA)
    return_jump_offset = len(code)
    return_jump_va = SCREEN_CAVE_VA + return_jump_offset
    code += b"\xE9" + rel32(return_jump_va + 5, SCREEN_RETURN_VA)

    for fixup in jump_fixups:
        branch_next_va = SCREEN_CAVE_VA + fixup + 4
        code[fixup : fixup + 4] = rel32(branch_next_va, return_jump_va)
    return bytes(code)


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported Game.exe: {actual_hash}")
    output = bytearray(source)

    if bytes(output[BINK_HOOK_FILE : BINK_HOOK_FILE + 6]) != BINK_HOOK_EXPECTED:
        raise SystemExit("Bink hook guard failed")
    bink = bink_cave()
    if bytes(output[BINK_CAVE_FILE : BINK_CAVE_FILE + len(bink)]) != b"\x00" * len(bink):
        raise SystemExit("Bink code-cave guard failed")
    output[BINK_CAVE_FILE : BINK_CAVE_FILE + len(bink)] = bink
    output[BINK_HOOK_FILE : BINK_HOOK_FILE + 6] = (
        b"\xE9" + rel32(BINK_HOOK_VA + 5, BINK_CAVE_VA) + b"\x90"
    )

    if bytes(output[SCREEN_HOOK_FILE : SCREEN_HOOK_FILE + 5]) != SCREEN_HOOK_EXPECTED:
        raise SystemExit("Screen-creation hook guard failed")
    screen = screen_cave()
    if bytes(output[SCREEN_CAVE_FILE : SCREEN_CAVE_FILE + len(screen)]) != b"\x00" * len(screen):
        raise SystemExit("Screen code-cave guard failed")
    output[SCREEN_CAVE_FILE : SCREEN_CAVE_FILE + len(screen)] = screen
    output[SCREEN_HOOK_FILE : SCREEN_HOOK_FILE + 5] = (
        b"\xE9" + rel32(SCREEN_HOOK_VA + 5, SCREEN_CAVE_VA)
    )

    if bytes(output[LEGAL_TIMER_BRANCH_FILE : LEGAL_TIMER_BRANCH_FILE + 2]) != LEGAL_TIMER_BRANCH_EXPECTED:
        raise SystemExit("Legal-screen timer branch guard failed")
    # JAE expiration_path -> JMP expiration_path. The retail readiness check at
    # 0x0049EBC8 and native completion call remain intact.
    output[LEGAL_TIMER_BRANCH_FILE] = 0xEB

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Bink cave: 0x{BINK_CAVE_VA:08X} ({len(bink)} bytes)")
    print(f"Screen-filter cave: 0x{SCREEN_CAVE_VA:08X} ({len(screen)} bytes)")
    print("Legal screen: timer bypass with retail readiness guard preserved")
    print("Screen IDs suppressed before construction: 60, 61")


if __name__ == "__main__":
    main()
