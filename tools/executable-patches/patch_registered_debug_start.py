#!/usr/bin/env python3
"""Install a dynamically registered, retail-owned Debug Start lifecycle."""

from __future__ import annotations

import hashlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME / "d3d9.pre-debugstart-no-pause.D80470FE.dll"
OUTPUT = GAME / "d3d9.playground-registered-debug-start.dll"
HELPER = ROOT / "analysis" / "spawn-research" / "registered_debug_start.bin"
EXPECTED_SHA256 = "D80470FE7101DBEDEECC4E13327ACEDEA80F4AD495C5F8C6E08B7763767F2B4F"


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def main() -> None:
    data = bytearray(SOURCE.read_bytes())
    actual = digest(data)
    if actual != EXPECTED_SHA256:
        raise SystemExit(f"Unsupported source DLL: {actual}")

    helper = HELPER.read_bytes()
    # The assembled file contains find/create, close and manager-stack open
    # helpers. Keep all three in one guarded code cave.
    # The PE alignment gap after .text provides 0x130 executable bytes before
    # .data; stay below that boundary.
    if len(helper) > 0x120:
        raise SystemExit(f"Helper is too large: {len(helper)} bytes")
    close_signature = bytes.fromhex("A1 74 99 6A 00 85 C0")
    close_offset = helper.find(close_signature)
    if close_offset < 0:
        raise SystemExit("Close helper signature was not found")
    open_signature = bytes.fromhex("56 6A 3F B8 C7 87 49 00 FF D0 5E C3")
    open_offset = helper.find(open_signature)
    if open_offset < 0:
        raise SystemExit("Open helper signature was not found")

    close_call_offset = ((0xFBCD0 + close_offset) - (0x4549 + 5)) & 0xFFFFFFFF
    open_call_offset = ((0xFBCD0 + open_offset) - (0x9A24 + 5)) & 0xFFFFFFFF
    patches = (
        # Replace FoFDev's screen lookup with exact lookup + retail registration.
        (0x34B0, bytes.fromhex("53 BA 04 00 00"), bytes.fromhex("E9 1B 88 0F 00")),
        (0xFBCD0, b"\x00" * len(helper), helper),
        # Keep the source build's original 120-frame stabilization delay. An
        # earlier 30-frame experiment let startup replace screen 63 after it
        # was opened, so its later close never dispatched completion state 0x20.
        # Replace the separate prepare/focus calls with the retail open routine,
        # which also owns the manager's previous-screen stack.
        (
            0x9A24,
            bytes.fromhex(
                "BF 2D 88 49 00 89 F0 6A 3F FF D7 "
                "B8 C6 8A 49 00 C7 44 24 04 3F 00 00 00 89 34 24 FF D0 83 EC 08"
            ),
            b"\xE8" + open_call_offset.to_bytes(4, "little") +
            b"\x90" * 27,
        ),
        # The DualSense native report can emit repeated Cross edges while this
        # special setup screen is opening. Disable only its controller-confirm
        # call in this launcher; explicit mouse activation remains available,
        # and the normal game/controller build is unaffected.
        (0x55A1, bytes.fromhex("E8 DA F3 FF FF"), b"\x90" * 5),
        # Suppress the matching Enter/Space activation path in this launcher as
        # well; a stale key state was also observed to auto-submit the focused
        # item. The ImGui mouse-button call remains intact.
        (0x6609, bytes.fromhex("E8 72 E3 FF FF"), b"\x90" * 5),
        # Dispatch class completion only after its native animation tracks exist.
        (
            0x4549,
            bytes.fromhex("B8 32 79 49 00 FF D0"),
            b"\xE8" + close_call_offset.to_bytes(4, "little") + b"\x90\x90",
        ),
    )

    for offset, expected, replacement in patches:
        observed = bytes(data[offset : offset + len(expected)])
        if observed != expected:
            raise SystemExit(f"Patch guard failed at 0x{offset:X}: {observed.hex(' ')}")
        data[offset : offset + len(replacement)] = replacement

    OUTPUT.write_bytes(data)
    print(f"Wrote: {OUTPUT}")
    print(f"Helper bytes: {len(helper)} (close +0x{close_offset:X}, open +0x{open_offset:X})")
    print(f"Output SHA-256: {digest(data)}")


if __name__ == "__main__":
    main()
