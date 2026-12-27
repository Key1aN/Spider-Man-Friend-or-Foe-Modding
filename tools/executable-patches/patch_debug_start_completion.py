#!/usr/bin/env python3
"""Route FoFDev Playground Start through Debug Start's completion callback."""

from __future__ import annotations

import hashlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME / "d3d9.pre-debugstart-no-pause.D80470FE.dll"
OUTPUT = GAME / "d3d9.debugstart-completion.dll"
EXPECTED_SHA256 = "D80470FE7101DBEDEECC4E13327ACEDEA80F4AD495C5F8C6E08B7763767F2B4F"

PREPARE_SCREEN_HELPER = bytes.fromhex(
    "8B 0D 40 99 6A 00 85 C9 74 42 8B 91 04 04 00 00 "
    "85 D2 7E 38 81 FA 80 00 00 00 7F 30 4A 78 0F 83 "
    "7C D1 08 3F 75 F6 8B 44 D1 04 85 C0 75 1D 8B 91 "
    "04 04 00 00 4A 78 15 8B 44 D1 04 85 C0 74 F5 "
    "80 78 08 00 74 EF 83 78 64 00 75 E9 C3 31 C0 C3 90"
)
# Debug Start vtable +0x38 (0x0049AFD5) performs the missing completion:
# it queues front-end state 0x20 and advances the native startup lifecycle.
COMPLETE_DEBUG_START_HELPER = bytes.fromhex("89 F9 B8 D5 AF 49 00 FF D0 C3")
START_SCREEN_HELPER = bytes.fromhex(
    "8B 0D 40 99 6A 00 8B 91 04 04 00 00 4A 78 0F 83 "
    "7C D1 08 3F 75 F6 8B 44 D1 04 85 C0 75 28 56 89 "
    "CE 6A 3F B8 C7 87 49 00 FF D0 5E 8B 0D 40 99 6A "
    "00 8B 91 04 04 00 00 4A 78 0D 83 7C D1 08 3F 75 "
    "F6 8B 44 D1 04 C3 C3 31 C0 C3 90 90"
)

PATCHES = (
    (0x34B0, bytes.fromhex("53 BA 04 00 00"), bytes.fromhex("E9 1B 88 0F 00")),
    (0xFBCD0, b"\x00" * len(PREPARE_SCREEN_HELPER), PREPARE_SCREEN_HELPER),
    (0xFBD20, b"\x00" * len(COMPLETE_DEBUG_START_HELPER), COMPLETE_DEBUG_START_HELPER),
    (0xFBD40, b"\x00" * len(START_SCREEN_HELPER), START_SCREEN_HELPER),
    (0x44CC, bytes.fromhex("E8 DF EF FF FF"), bytes.fromhex("E8 6F 78 0F 00")),
    (0x99F5, bytes.fromhex("83 F8 77"), bytes.fromhex("83 F8 1D")),
    (
        0x9A24,
        bytes.fromhex("BF 2D 88 49 00 89 F0 6A 3F FF D7"),
        b"\x90" * 11,
    ),
    (
        0x9A2F,
        bytes.fromhex("B8 C6 8A 49 00 C7 44 24 04 3F 00 00 00 89 34 24 FF D0 83 EC 08"),
        b"\x90" * 21,
    ),
    (
        0x4549,
        bytes.fromhex("B8 32 79 49 00 FF D0"),
        bytes.fromhex("E8 D2 77 0F 00 90 90"),
    ),
)


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def main() -> None:
    data = bytearray(SOURCE.read_bytes())
    actual = digest(data)
    if actual != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported source DLL: {actual}")
    for offset, expected, replacement in PATCHES:
        observed = bytes(data[offset : offset + len(expected)])
        if observed != expected:
            raise SystemExit(f"Patch guard failed at 0x{offset:X}: {observed.hex(' ')}")
        data[offset : offset + len(replacement)] = replacement
    OUTPUT.write_bytes(data)
    print(f"Wrote: {OUTPUT}")
    print(f"Output SHA-256: {digest(data)}")


if __name__ == "__main__":
    main()
