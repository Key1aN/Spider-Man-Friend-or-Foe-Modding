from pathlib import Path
import struct, sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "FoFModelViewer"))
from fof_viewer.formats import read_dict, read_hashes, read_skeleton, absolute

root = Path(__file__).resolve().parents[2]
art = root / "Game Files" / "Spider-Man - Friend or Foe" / "art"
names = read_hashes(art / "hashid.bin")

for character in sys.argv[1:] or ["blackcat", "spiderman", "mysterio"]:
    path = art / "characters" / f"{character}.data"
    data = path.read_bytes()
    segments, instructions = read_dict(path.with_suffix(".dict"))
    rig = read_skeleton(data, segments, instructions, names)
    wanted = {value: i for i, value in enumerate(rig["hashes"])}
    segment = segments[3]
    candidates = []
    for offset in range(segment.offset, segment.offset + segment.size - 256 + 1, 4):
        values = struct.unpack_from("<64I", data, offset)
        score = sum(value in wanted for value in values)
        if score >= 8:
            candidates.append((score, offset, values))
    print(f"\n{character}: segment3=0x{segment.offset:X}+0x{segment.size:X}, bones={len(wanted)}")
    for score, offset, values in sorted(candidates, reverse=True)[:12]:
        labels = [names.get(v, f"{v:08X}") for v in values[:12]]
        print(f"  score={score:2d} offset=0x{offset:X} rel=0x{offset-segment.offset:X}: {labels}")
