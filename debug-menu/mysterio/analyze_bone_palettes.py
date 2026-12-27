from __future__ import annotations

import collections
from pathlib import Path
import struct


PROJECT = Path(__file__).resolve().parents[2]
ART = PROJECT / "Game Files" / "Spider-Man - Friend or Foe" / "art"

hash_data = (ART / "hashid.bin").read_bytes()
count = struct.unpack_from("<I", hash_data)[0]
string_base = 4 + count * 8
bone_names: dict[int, str] = {}
for index in range(count):
    value, relative = struct.unpack_from("<II", hash_data, 4 + index * 8)
    start = string_base + relative
    end = hash_data.find(b"\0", start)
    name = hash_data[start:end].decode("utf-8", "replace")
    if name.lower().startswith("bip01"):
        bone_names[value] = name

for character in ("mysterio", "greengoblin"):
    data = (ART / "characters" / f"{character}.data").read_bytes()
    hits: list[tuple[int, str]] = []
    for value, name in bone_names.items():
        pattern = struct.pack("<I", value)
        position = 0
        while True:
            position = data.find(pattern, position)
            if position < 0:
                break
            hits.append((position, name))
            position += 1

    bins = collections.Counter(position // 0x100 for position, _ in hits)
    print(f"\n### {character}: {len(hits)} bone-hash references")
    for window, frequency in bins.most_common(30):
        start = window * 0x100
        print(f"{start:08X}-{start + 0xFF:08X}: {frequency}")
        entries = sorted(item for item in hits if item[0] // 0x100 == window)
        for position, name in entries[:12]:
            print(f"  {position:08X} {name}")
