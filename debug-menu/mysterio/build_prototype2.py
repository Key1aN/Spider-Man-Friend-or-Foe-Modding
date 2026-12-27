from __future__ import annotations

import hashlib
from pathlib import Path
import shutil


PROJECT = Path(__file__).resolve().parents[2]
GAME = PROJECT / "Game Files" / "Spider-Man - Friend or Foe"
MOD = Path(__file__).resolve().parent
SOURCE = GAME / "art" / "characters" / "mysterio.data"
BACKUP = MOD / "originals" / "mysterio.data"
BUILT = MOD / "built" / "mysterio.data"

EXPECTED_SOURCE_SHA256 = (
    "9901f47c6ba06e6b417b18f5a97340e946e1099622ef1bac06d93a308451d756"
)
EXPECTED_PATCHES = {
    0xCF00C: (b"Mysterio", b"BlackCat"),
    0xFD03C: (b"mysterio", b"blackcat"),
    0xFFC34: (b"Mysterio", b"BlackCat"),
}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


source = SOURCE.read_bytes()
actual = sha256(source)
if actual != EXPECTED_SOURCE_SHA256:
    raise SystemExit(
        f"Refusing unknown/already modified mysterio.data: expected "
        f"{EXPECTED_SOURCE_SHA256}, got {actual}"
    )

BACKUP.parent.mkdir(parents=True, exist_ok=True)
BUILT.parent.mkdir(parents=True, exist_ok=True)
if BACKUP.exists() and sha256(BACKUP.read_bytes()) != EXPECTED_SOURCE_SHA256:
    raise SystemExit(f"Refusing unexpected backup file: {BACKUP}")
if not BACKUP.exists():
    shutil.copy2(SOURCE, BACKUP)

patched = bytearray(source)
for offset, (old, new) in EXPECTED_PATCHES.items():
    if len(old) != len(new) or source[offset : offset + len(old)] != old:
        raise SystemExit(f"Guard failed at 0x{offset:X}")
    patched[offset : offset + len(old)] = new

BUILT.write_bytes(patched)
shutil.copy2(BUILT, SOURCE)

print(f"backup={BACKUP}")
print(f"built={BUILT}")
print(f"installed={SOURCE}")
print(f"installed_sha256={sha256(patched)}")
print("changed_offsets=" + ",".join(f"0x{x:X}" for x in EXPECTED_PATCHES))
