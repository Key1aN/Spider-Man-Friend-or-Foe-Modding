from __future__ import annotations

import argparse
import json
import mmap
from pathlib import Path
import struct
import sys


HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
sys.path.insert(0, str(PROJECT / "mods" / "playable-mysterio" / "research_deps"))
sys.path.insert(0, str(PROJECT / "fof-research-toolkit"))

from minidump.minidumpfile import MinidumpFile  # noqa: E402
from fof_tool import parse_hashid_bytes, primary_bone_sequence  # noqa: E402


ART = PROJECT / "Game Files" / "Spider-Man - Friend or Foe" / "art"
HASHID = ART / "hashid.bin"
MYSTERIO = ART / "characters" / "mysterio.data"
GOBLIN2 = PROJECT / "mods" / "playable-mysterio" / "originals" / "goblin2.data"


def occurrences(view: mmap.mmap, pattern: bytes) -> list[int]:
    result: list[int] = []
    cursor = 0
    while True:
        cursor = view.find(pattern, cursor)
        if cursor < 0:
            return result
        result.append(cursor)
        cursor += 1


def main() -> int:
    parser = argparse.ArgumentParser(description="Inspect live Friend or Foe Mysterio state")
    parser.add_argument("dump", type=Path)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()

    names = parse_hashid_bytes(HASHID.read_bytes())
    hashes = {name.lower(): value for value, name in names.items()}
    mysterio_rig = primary_bone_sequence(MYSTERIO.read_bytes(), names)
    goblin_rig = primary_bone_sequence(GOBLIN2.read_bytes(), names)
    if not mysterio_rig or not goblin_rig:
        raise SystemExit("Unable to derive reference skeleton signatures")

    dump = MinidumpFile.parse(str(args.dump))
    segments = dump.memory_segments_64.memory_segments

    def virtual_address(file_offset: int) -> int | None:
        for segment in segments:
            if segment.start_file_address <= file_offset < segment.start_file_address + segment.size:
                return segment.start_virtual_address + file_offset - segment.start_file_address
        return None

    def virtual_hits(view: mmap.mmap, pattern: bytes) -> list[int]:
        return [
            address for offset in occurrences(view, pattern)
            if (address := virtual_address(offset)) is not None
        ]

    def rig_pattern(rig: dict[str, object]) -> bytes:
        return b"".join(struct.pack("<I", hashes[name.lower()]) for name in rig["bones"])

    cape_names = [
        name for name in mysterio_rig["bones"]
        if "capeleft" in name or "capemid" in name or "caperight" in name
    ]
    with args.dump.open("rb") as handle:
        view = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
        mysterio_hits = virtual_hits(view, rig_pattern(mysterio_rig))
        goblin_hits = virtual_hits(view, rig_pattern(goblin_rig))
        cape_hits = {
            name: virtual_hits(view, struct.pack("<I", hashes[name.lower()]))
            for name in cape_names
        }
        helmet_path_hits = virtual_hits(
            view, struct.pack("<I", hashes["mysterio/myst_helmet"])
        )
        helmet_material_hits = virtual_hits(
            view, struct.pack("<I", hashes["mysteriohelmet"])
        )
        view.close()

    cape_runtime_hits = sorted({
        address for hits in cape_hits.values() for address in hits
        if address >= 0x08000000
    })
    report = {
        "dump": str(args.dump.resolve()),
        "mysterio_68_bone_rig_addresses": [f"0x{x:08X}" for x in mysterio_hits],
        "goblin2_57_bone_rig_addresses": [f"0x{x:08X}" for x in goblin_hits],
        "cape_runtime_candidate_addresses": [f"0x{x:08X}" for x in cape_runtime_hits],
        "helmet_attachment_hash_addresses": [f"0x{x:08X}" for x in helmet_path_hits],
        "helmet_material_hash_addresses": [f"0x{x:08X}" for x in helmet_material_hits],
        "interpretation": {
            "mysterio_rig_signature_present": bool(mysterio_hits),
            "goblin2_rig_signature_present": bool(goblin_hits),
            "cape_runtime_candidates_present": bool(cape_runtime_hits),
            "helmet_attachment_loaded": bool(helmet_path_hits),
            "helmet_material_known": bool(helmet_material_hits),
        },
    }
    output = json.dumps(report, indent=2)
    print(output)
    if args.json:
        args.json.write_text(output + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
