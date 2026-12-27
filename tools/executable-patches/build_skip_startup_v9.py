#!/usr/bin/env python3
"""Enable the retail engine's native startup-skip state for the supported build."""

from __future__ import annotations

import hashlib
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.v9.exe"
EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

PATCH_FILE = 0x000D8B48
PATCH_VA = 0x004D9748
RETURN_VA = 0x004D9ADF
SKIP_START_GLOBAL = 0x0069EA71
EXPECTED = bytes.fromhex(
    "80 3D 71 EA 69 00 00 0F 85 8A 03 00 00 E8 18 F4 FB FF"
)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def rel32(source_next_va: int, target_va: int) -> bytes:
    return struct.pack("<i", target_va - source_next_va)


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported Game.exe: {actual_hash}")
    if source[PATCH_FILE : PATCH_FILE + len(EXPECTED)] != EXPECTED:
        raise SystemExit("Native skip-state guard failed")

    # mov byte ptr [SkipStart],1; jmp retail_skip_destination; padding
    patch = bytearray(b"\xC6\x05" + struct.pack("<I", SKIP_START_GLOBAL) + b"\x01")
    jump_va = PATCH_VA + len(patch)
    patch += b"\xE9" + rel32(jump_va + 5, RETURN_VA)
    patch += b"\x90" * (len(EXPECTED) - len(patch))

    output = bytearray(source)
    output[PATCH_FILE : PATCH_FILE + len(patch)] = patch
    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print("Native SkipStart forced before startup queue/screen dispatch")


if __name__ == "__main__":
    main()
