#!/usr/bin/env python3
"""Keep the retail Debug Start screen as the active startup lifecycle."""

from __future__ import annotations

import hashlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME / "d3d9.pre-debugstart-no-pause.D80470FE.dll"
OUTPUT = GAME / "d3d9.debugstart-native-boot.dll"
EXPECTED_SHA256 = "D80470FE7101DBEDEECC4E13327ACEDEA80F4AD495C5F8C6E08B7763767F2B4F"

CLOSE_SCREEN_HELPER = bytes.fromhex("89 FE B8 32 79 49 00 FF D0 C3")

PATCHES = (
    # Prepare while the startup Debug Start object is still registered. Keep
    # the original activation/focus calls so it owns the underlying lifecycle.
    (0x99F5, bytes.fromhex("83 F8 77"), bytes.fromhex("83 F8 1D")),
    # Restore ESI before the retail close routine; EDI contains screen 63 here.
    (0xFBD20, b"\x00" * len(CLOSE_SCREEN_HELPER), CLOSE_SCREEN_HELPER),
    (0x4549, bytes.fromhex("B8 32 79 49 00 FF D0"), bytes.fromhex("E8 D2 77 0F 00 90 90")),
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
