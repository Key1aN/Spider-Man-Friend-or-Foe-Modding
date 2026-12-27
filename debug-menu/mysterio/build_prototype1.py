from __future__ import annotations

import hashlib
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[2]
GAME = PROJECT / "Game Files" / "Spider-Man - Friend or Foe"
SOURCE = GAME / "Game.exe"
OUTPUT = GAME / "Game.PlayableMysterio.P1.exe"

EXPECTED_SOURCE_SHA256 = (
    "e6c9f2bbe3ba72aae18ec93bf5c088a2e0b4861a073cfbfcf899806afb413e5a"
)
PATCH_OFFSET = 0x175900
ORIGINAL = b"blackcat\0"
REPLACEMENT = b"mysterio\0"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


source = SOURCE.read_bytes()
actual_hash = sha256(source)
if actual_hash != EXPECTED_SOURCE_SHA256:
    raise SystemExit(
        f"Refusing unknown Game.exe: expected {EXPECTED_SOURCE_SHA256}, got {actual_hash}"
    )

found = source.find(ORIGINAL, PATCH_OFFSET, PATCH_OFFSET + 0x100)
if found < 0:
    raise SystemExit("Expected Black Cat resource-name entry was not found")
if source.find(ORIGINAL, found + 1, PATCH_OFFSET + 0x100) >= 0:
    raise SystemExit("Resource-name entry was not unique in the guarded region")

patched = bytearray(source)
patched[found : found + len(ORIGINAL)] = REPLACEMENT
OUTPUT.write_bytes(patched)

print(f"source_sha256={actual_hash}")
print(f"patch_offset=0x{found:X}")
print(f"output={OUTPUT}")
print(f"output_sha256={sha256(patched)}")
