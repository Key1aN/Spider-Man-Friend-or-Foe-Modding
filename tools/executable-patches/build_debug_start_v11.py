#!/usr/bin/env python3
"""Build the standalone launcher used for the retail debug-start screen.

The build preserves the accepted V10 startup fixes. It replaces the normal hub
class behind required manager ID 9 with the retail blank-screen class, then
creates original screen 63. This satisfies the update loop while leaving enough
front-end arena memory for debugstart.fen.

The retail source and V10 artifact are never modified.
"""

from __future__ import annotations

import struct

import build_skip_startup_v10 as v10


OUTPUT = v10.v8.GAME_DIR / "Game.FoFDev.OriginalDebugStart.exe"
SCREEN_FACTORY_CASE9_FILE = 0x9904A
SCREEN_FACTORY_CASE9_EXPECTED = 0x00498F7F
SCREEN_FACTORY_BLANK_CASE_VA = 0x00499742


def screen_cave() -> bytes:
    code = bytearray()

    code += bytes.fromhex("81 3C 24 3C 00 00 00 0F 84")
    columbia_fixup = len(code)
    code += b"\x00" * 4
    code += bytes.fromhex("81 3C 24 3D 00 00 00 0F 84")
    merchandise_fixup = len(code)
    code += b"\x00" * 4

    # The factory table maps ID 9 to the tiny retail blank-screen class below.
    # Create that compatibility entry first, then activate real Debug Start 63.
    code += bytes.fromhex("81 3C 24 09 00 00 00 75 14")
    dummy_call_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + v10.rel32(dummy_call_va + 5, v10.CREATE_SCREEN_VA)
    code += bytes.fromhex("6A 3F")
    debug_call_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + v10.rel32(debug_call_va + 5, v10.CREATE_SCREEN_VA)
    code += bytes.fromhex("83 C4 04")

    dual_return_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE9" + v10.rel32(dual_return_va + 5, v10.SCREEN_RETURN_VA)

    normal_call_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + v10.rel32(normal_call_va + 5, v10.CREATE_SCREEN_VA)
    normal_return_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE9" + v10.rel32(normal_return_va + 5, v10.SCREEN_RETURN_VA)

    merchandise_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xFF\x35" + struct.pack("<I", v10.MERCH_SETUP_ARG_A)
    code += b"\xFF\x35" + struct.pack("<I", v10.MERCH_SETUP_ARG_B)
    setup_call_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE8" + v10.rel32(setup_call_va + 5, v10.MERCH_SETUP_VA)
    code += bytes.fromhex("83 C4 08")
    skip_return_va = v10.SCREEN_CAVE_VA + len(code)
    code += b"\xE9" + v10.rel32(skip_return_va + 5, v10.SCREEN_RETURN_VA)

    columbia_next = v10.SCREEN_CAVE_VA + columbia_fixup + 4
    code[columbia_fixup : columbia_fixup + 4] = v10.rel32(columbia_next, skip_return_va)
    merchandise_next = v10.SCREEN_CAVE_VA + merchandise_fixup + 4
    code[merchandise_fixup : merchandise_fixup + 4] = v10.rel32(merchandise_next, merchandise_va)
    return bytes(code)


def main() -> None:
    source_path = v10.v8.SOURCE
    source = source_path.read_bytes()
    actual_hash = v10.sha256(source)
    if actual_hash != v10.v8.EXPECTED_SHA256:
        preserved_retail = v10.v8.GAME_DIR / "Game.Retail.Original.E6C9F2BBE3BA.exe"
        source = preserved_retail.read_bytes()
        actual_hash = v10.sha256(source)
        if actual_hash != v10.v8.EXPECTED_SHA256:
            raise SystemExit(f"Unsupported retail source: {actual_hash}")
    output = bytearray(source)

    if bytes(output[v10.v8.BINK_HOOK_FILE : v10.v8.BINK_HOOK_FILE + 6]) != v10.v8.BINK_HOOK_EXPECTED:
        raise SystemExit("Bink hook guard failed")
    bink = v10.v8.bink_cave()
    if bytes(output[v10.v8.BINK_CAVE_FILE : v10.v8.BINK_CAVE_FILE + len(bink)]) != b"\x00" * len(bink):
        raise SystemExit("Bink code-cave guard failed")
    output[v10.v8.BINK_CAVE_FILE : v10.v8.BINK_CAVE_FILE + len(bink)] = bink
    output[v10.v8.BINK_HOOK_FILE : v10.v8.BINK_HOOK_FILE + 6] = (
        b"\xE9" + v10.rel32(v10.v8.BINK_HOOK_VA + 5, v10.v8.BINK_CAVE_VA) + b"\x90"
    )

    if bytes(output[v10.SCREEN_HOOK_FILE : v10.SCREEN_HOOK_FILE + 5]) != v10.SCREEN_HOOK_EXPECTED:
        raise SystemExit("Screen-creation hook guard failed")
    # Preserve V10's lifecycle-safe handling for splash screens 60 and 61.
    # The runtime proxy completes Debug Start's retail lifecycle after the
    # front-end and renderer are initialized.
    screen = screen_cave()
    if bytes(output[v10.SCREEN_CAVE_FILE : v10.SCREEN_CAVE_FILE + len(screen)]) != b"\x00" * len(screen):
        raise SystemExit("Screen code-cave guard failed")
    output[v10.SCREEN_CAVE_FILE : v10.SCREEN_CAVE_FILE + len(screen)] = screen
    output[v10.SCREEN_HOOK_FILE : v10.SCREEN_HOOK_FILE + 5] = (
        b"\xE9" + v10.rel32(v10.SCREEN_HOOK_VA + 5, v10.SCREEN_CAVE_VA)
    )

    if struct.unpack_from("<I", output, SCREEN_FACTORY_CASE9_FILE)[0] != SCREEN_FACTORY_CASE9_EXPECTED:
        raise SystemExit("Screen-9 factory entry guard failed")
    struct.pack_into("<I", output, SCREEN_FACTORY_CASE9_FILE, SCREEN_FACTORY_BLANK_CASE_VA)

    if bytes(output[v10.v8.LEGAL_TIMER_BRANCH_FILE : v10.v8.LEGAL_TIMER_BRANCH_FILE + 2]) != v10.v8.LEGAL_TIMER_BRANCH_EXPECTED:
        raise SystemExit("Legal-screen timer branch guard failed")
    output[v10.v8.LEGAL_TIMER_BRANCH_FILE] = 0xEB

    OUTPUT.write_bytes(output)
    print(f"Wrote: {OUTPUT}")
    print(f"Source SHA-256: {actual_hash}")
    print(f"Output SHA-256: {v10.sha256(output)}")
    print(f"Screen cave: 0x{v10.SCREEN_CAVE_VA:08X} ({len(screen)} bytes)")
    print("Screen 9 uses the retail blank class; original debug-start screen 63 is activated second")


if __name__ == "__main__":
    main()
