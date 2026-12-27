#!/usr/bin/env python3
"""Build a separate, hash-gated executable that omits the startup Bink queue."""

from __future__ import annotations

import hashlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME_DIR = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME_DIR / "Game.exe"
OUTPUT = GAME_DIR / "Game.FoFDev.SkipStartup.exe"

EXPECTED_SHA256 = "E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A"

# File offsets of the five CALL rel32 instructions in the startup-only routine
# at VA 0x00498B72. Each call appends one dedicated logo Bink path to the
# five-entry startup queue. The surrounding initialization and transition call
# are intentionally preserved.
PATCHES = {
    0x00097F80: bytes.fromhex("E8 12 73 00 00"),  # publish.bik
    0x00097F8A: bytes.fromhex("E8 08 73 00 00"),  # nlg.bik
    0x00097F94: bytes.fromhex("E8 FE 72 00 00"),  # beenox.bik
    0x00097F9E: bytes.fromhex("E8 F4 72 00 00"),  # marvel.bik
    0x00097FA8: bytes.fromhex("E8 EA 72 00 00"),  # columbia.bik
}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def main() -> None:
    source = SOURCE.read_bytes()
    actual_hash = sha256(source)
    if actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            f"Unsupported Game.exe: expected {EXPECTED_SHA256}, got {actual_hash}"
        )

    output = bytearray(source)
    for offset, expected in PATCHES.items():
        actual = bytes(output[offset : offset + len(expected)])
        if actual != expected:
            raise SystemExit(
                f"Guard failed at file+0x{offset:X}: "
                f"expected {expected.hex(' ')}, got {actual.hex(' ')}"
            )
        output[offset : offset + len(expected)] = b"\x90" * len(expected)

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {sha256(output)}")
    print(f"Patched queue calls: {len(PATCHES)}")


if __name__ == "__main__":
    main()
