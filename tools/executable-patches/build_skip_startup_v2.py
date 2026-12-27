#!/usr/bin/env python3
"""Build the conditional startup-logo completion experiment.

Unlike v1, this keeps the normal five-item queue. At the movie update point it
uses the game's existing completion/cleanup path only when the current queue
entry is one of the five dedicated startup-logo path pointers. Other movies
execute the original branch and input logic.
"""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.v2.exe"

EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

IMAGE_BASE = 0x00400000
HOOK_FILE = 0x0009F312
HOOK_VA = 0x0049FF12
HOOK_EXPECTED = bytes.fromhex("0F 85 D5 00 00 00")

CAVE_FILE = 0x00154835
CAVE_VA = 0x00555435
RETURN_VA = 0x0049FF1E
CLEANUP_VA = 0x0049FFED

CURRENT_QUEUE_ENTRY = 0x006975EC
STARTUP_PATH_POINTERS = (
    0x0056B898,  # publish.bik
    0x0056B8B4,  # nlg.bik
    0x0056B8CC,  # beenox.bik
    0x0056B8E8,  # marvel.bik
    0x0056B904,  # columbia.bik
)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def build_cave() -> bytes:
    code = bytearray(b"\xA1" + struct.pack("<I", CURRENT_QUEUE_ENTRY))
    for path_pointer in STARTUP_PATH_POINTERS:
        code += b"\x3D" + struct.pack("<I", path_pointer)  # cmp eax, imm32
        jump_va = CAVE_VA + len(code)
        code += b"\x0F\x84" + rel32(jump_va + 6, CLEANUP_VA)

    # Original instruction displaced by the hook, followed by fall-through to
    # the original non-startup movie logic.
    code += bytes.fromhex("38 9D 8A 01 00 00")  # cmp byte ptr [ebp+18A], bl
    jump_va = CAVE_VA + len(code)
    code += b"\xE9" + rel32(jump_va + 5, RETURN_VA)
    return bytes(code)


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            f"Unsupported Game.exe: expected {EXPECTED_SHA256}, got {actual_hash}"
        )

    output = bytearray(source)
    if bytes(output[HOOK_FILE : HOOK_FILE + 6]) != HOOK_EXPECTED:
        raise SystemExit("Hook guard failed")

    cave = build_cave()
    cave_original = bytes(output[CAVE_FILE : CAVE_FILE + len(cave)])
    if cave_original != b"\x00" * len(cave):
        raise SystemExit("Code-cave guard failed: expected zero padding")

    output[CAVE_FILE : CAVE_FILE + len(cave)] = cave
    hook = b"\xE9" + rel32(HOOK_VA + 5, CAVE_VA) + b"\x90"
    output[HOOK_FILE : HOOK_FILE + len(hook)] = hook

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Hook VA: 0x{HOOK_VA:08X}")
    print(f"Code cave VA: 0x{CAVE_VA:08X} ({len(cave)} bytes)")


if __name__ == "__main__":
    main()
