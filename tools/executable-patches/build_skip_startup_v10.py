#!/usr/bin/env python3
"""Build the lifecycle-safe zero-frame startup bypass.

V10 retains v8's legal timer and Bink handling. Columbia is suppressed before
construction. Merchandise is also suppressed, but its required one-time global
front-end setup is executed first so later save/level resource loading remains
initialized.
"""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path

import build_skip_startup_v8 as v8


OUTPUT = v8.GAME_DIR / "Game.FoFDev.SkipStartup.v10.exe"
SCREEN_CAVE_FILE = v8.SCREEN_CAVE_FILE
SCREEN_CAVE_VA = v8.SCREEN_CAVE_VA
SCREEN_HOOK_FILE = v8.SCREEN_HOOK_FILE
SCREEN_HOOK_VA = v8.SCREEN_HOOK_VA
SCREEN_HOOK_EXPECTED = v8.SCREEN_HOOK_EXPECTED
SCREEN_RETURN_VA = v8.SCREEN_RETURN_VA
CREATE_SCREEN_VA = v8.CREATE_SCREEN_VA

MERCH_SETUP_ARG_A = 0x0069EBA8
MERCH_SETUP_ARG_B = 0x0069EB7C
MERCH_SETUP_VA = 0x004B5C8F


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def screen_cave() -> bytes:
    code = bytearray()

    # Columbia (60): skip directly after its required earlier initialization.
    code += bytes.fromhex("81 3C 24 3C 00 00 00 0F 84")
    columbia_fixup = len(code)
    code += b"\x00" * 4

    # Merchandise (61): run its native global setup, then skip construction.
    code += bytes.fromhex("81 3C 24 3D 00 00 00 0F 84")
    merchandise_fixup = len(code)
    code += b"\x00" * 4

    call_retail_va = SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + rel32(call_retail_va + 5, CREATE_SCREEN_VA)
    retail_return_va = SCREEN_CAVE_VA + len(code)
    code += b"\xE9" + rel32(retail_return_va + 5, SCREEN_RETURN_VA)

    merchandise_va = SCREEN_CAVE_VA + len(code)
    code += b"\xFF\x35" + struct.pack("<I", MERCH_SETUP_ARG_A)
    code += b"\xFF\x35" + struct.pack("<I", MERCH_SETUP_ARG_B)
    setup_call_va = SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + rel32(setup_call_va + 5, MERCH_SETUP_VA)
    code += bytes.fromhex("83 C4 08")

    skip_return_va = SCREEN_CAVE_VA + len(code)
    code += b"\xE9" + rel32(skip_return_va + 5, SCREEN_RETURN_VA)

    columbia_next = SCREEN_CAVE_VA + columbia_fixup + 4
    code[columbia_fixup : columbia_fixup + 4] = rel32(columbia_next, skip_return_va)
    merchandise_next = SCREEN_CAVE_VA + merchandise_fixup + 4
    code[merchandise_fixup : merchandise_fixup + 4] = rel32(merchandise_next, merchandise_va)
    return bytes(code)


def main() -> None:
    source = v8.SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != v8.EXPECTED_SHA256:
        raise SystemExit(f"Unsupported Game.exe: {actual_hash}")
    output = bytearray(source)

    if bytes(output[v8.BINK_HOOK_FILE : v8.BINK_HOOK_FILE + 6]) != v8.BINK_HOOK_EXPECTED:
        raise SystemExit("Bink hook guard failed")
    bink = v8.bink_cave()
    if bytes(output[v8.BINK_CAVE_FILE : v8.BINK_CAVE_FILE + len(bink)]) != b"\x00" * len(bink):
        raise SystemExit("Bink code-cave guard failed")
    output[v8.BINK_CAVE_FILE : v8.BINK_CAVE_FILE + len(bink)] = bink
    output[v8.BINK_HOOK_FILE : v8.BINK_HOOK_FILE + 6] = (
        b"\xE9" + rel32(v8.BINK_HOOK_VA + 5, v8.BINK_CAVE_VA) + b"\x90"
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

    if bytes(output[v8.LEGAL_TIMER_BRANCH_FILE : v8.LEGAL_TIMER_BRANCH_FILE + 2]) != v8.LEGAL_TIMER_BRANCH_EXPECTED:
        raise SystemExit("Legal-screen timer branch guard failed")
    output[v8.LEGAL_TIMER_BRANCH_FILE] = 0xEB

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Screen cave: 0x{SCREEN_CAVE_VA:08X} ({len(screen)} bytes)")
    print("Merchandise global setup preserved before zero-frame bypass")


if __name__ == "__main__":
    main()
