from __future__ import annotations

from pathlib import Path
import shutil


PROJECT = Path(__file__).resolve().parents[2]
GAME = PROJECT / "Game Files" / "Spider-Man - Friend or Foe"
MOD = Path(__file__).resolve().parent
BACKUP = MOD / "originals" / "mysterio.data"
TARGET = GAME / "art" / "characters" / "mysterio.data"

if not BACKUP.exists():
    raise SystemExit(f"Backup does not exist: {BACKUP}")
shutil.copy2(BACKUP, TARGET)
print(f"restored={TARGET}")
