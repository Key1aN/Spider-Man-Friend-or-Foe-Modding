from __future__ import annotations

import collections
import csv
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import struct
import sys


ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Game Files" / "Spider-Man - Friend or Foe" / "art"
TOOL_PATH = ROOT / "fof-research-toolkit" / "fof_tool.py"
OUT = Path(__file__).resolve().parent
CHARACTERS = (
    "mysterio",
    "spiderman",
    "goblin2",
    "venom",
    "docockboss",
    "greengoblinboss",
    "rhinoboss",
    "sandmanboss",
    "scorpionboss",
    "venomboss",
)


def load_tool():
    spec = importlib.util.spec_from_file_location("fof_tool_inventory", TOOL_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {TOOL_PATH}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def sha256(blob: bytes) -> str:
    return hashlib.sha256(blob).hexdigest()


def ascii_strings(blob: bytes, minimum: int = 4):
    pattern = re.compile(rb"[\x20-\x7e]{%d,}" % minimum)
    for match in pattern.finditer(blob):
        yield match.start(), match.group().decode("ascii", "replace")


def write_csv(path: Path, fieldnames: list[str], rows: list[dict]):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8-sig") as handle:
        writer = csv.DictWriter(handle, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


def main() -> None:
    tool = load_tool()
    names = tool.parse_hashid_bytes((ART / "hashid.bin").read_bytes())
    comparison: dict[str, dict] = {}

    for character in CHARACTERS:
        source_data = ART / "characters" / f"{character}.data"
        source_dict = source_data.with_suffix(".dict")
        char_out = OUT / "extracted" / character
        char_out.mkdir(parents=True, exist_ok=True)

        data = source_data.read_bytes()
        dict_blob = source_dict.read_bytes()
        header, instructions = tool.parse_dict_bytes(dict_blob)

        # Full byte-preserving physical extraction. Empty segments are recorded
        # in the manifest but intentionally do not create zero-byte artifacts.
        segment_rows = []
        for segment in header.segments:
            blob = data[segment.offset:segment.end]
            output_file = None
            if blob:
                output_file = f"segments/segment_{segment.index}.bin"
                destination = char_out / output_file
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(blob)
            segment_rows.append({
                "index": segment.index,
                "offset": segment.offset,
                "offset_hex": f"0x{segment.offset:X}",
                "size": segment.size,
                "size_hex": f"0x{segment.size:X}",
                "alignment": segment.alignment,
                "sha256": sha256(blob),
                "output_file": output_file,
            })

        instruction_rows = [{
            "index": item.index,
            "opcode": f"0x{item.opcode:08X}",
            "high_byte": f"0x{item.high_byte:02X}",
            "family": f"0x{item.family:04X}",
            "operation": f"0x{item.operation:02X}",
            "argument": item.argument,
            "argument_hex": f"0x{item.argument:X}",
            "value": item.value,
            "value_hex": f"0x{item.value:X}",
        } for item in instructions]
        write_csv(char_out / "dictionary_instructions.csv", list(instruction_rows[0]), instruction_rows)

        family_counts = collections.Counter(item.family for item in instructions)
        family_ops: dict[int, collections.Counter[int]] = collections.defaultdict(collections.Counter)
        for item in instructions:
            family_ops[item.family][item.operation] += 1
        family_rows = [{
            "family": f"0x{family:04X}",
            "instruction_count": count,
            "operations": " ".join(
                f"0x{operation:02X}:{op_count}"
                for operation, op_count in sorted(family_ops[family].items())
            ),
        } for family, count in sorted(family_counts.items())]
        write_csv(char_out / "resource_families.csv", list(family_rows[0]), family_rows)

        # Hash-name occurrences expose named bones, materials, textures, effects,
        # sockets, and other resources without pretending every hash is a filename.
        occurrence_rows = []
        unique_names: dict[str, int] = collections.Counter()
        for offset in range(0, len(data) - 3, 4):
            value = struct.unpack_from("<I", data, offset)[0]
            name = names.get(value)
            if name is not None:
                occurrence_rows.append({
                    "offset": offset,
                    "offset_hex": f"0x{offset:X}",
                    "hash": f"0x{value:08X}",
                    "name": name,
                })
                unique_names[name] += 1
        write_csv(char_out / "resolved_hash_occurrences.csv", list(occurrence_rows[0]), occurrence_rows)
        unique_rows = [{"name": name, "occurrences": count}
                       for name, count in sorted(unique_names.items(), key=lambda x: x[0].lower())]
        write_csv(char_out / "resolved_names.csv", ["name", "occurrences"], unique_rows)

        string_rows = []
        for carrier, blob in (("data", data), ("dict", dict_blob)):
            for offset, value in ascii_strings(blob):
                string_rows.append({
                    "carrier": carrier,
                    "offset": offset,
                    "offset_hex": f"0x{offset:X}",
                    "string": value,
                })
        write_csv(char_out / "ascii_strings.csv", ["carrier", "offset", "offset_hex", "string"], string_rows)

        texture_report = tool.extract_textures(
            source_data, char_out / "textures", source_dict, ART / "hashid.bin"
        )

        mesh_rows = []
        for group in tool.find_mesh_groups(instructions):
            obj_path = char_out / "models" / f"group_{group.index}.obj"
            obj_path.parent.mkdir(parents=True, exist_ok=True)
            try:
                report = tool.extract_obj(
                    source_data, obj_path, source_dict, ART / "hashid.bin", group.index
                )
                obj_manifest = obj_path.with_suffix(obj_path.suffix + ".json")
                obj_manifest.write_text(
                    json.dumps(report, indent=2) + "\n", encoding="utf-8"
                )
                mesh_rows.append({
                    "group": group.index,
                    "status": "exported",
                    "obj": obj_path.relative_to(char_out).as_posix(),
                    "manifest": obj_path.with_suffix(obj_path.suffix + ".json").relative_to(char_out).as_posix(),
                    "metadata_offset": group.metadata_offset,
                    "index_size": group.index_size,
                    "vertex_size": group.vertex_size,
                    "submesh_count": len(report.get("meshes", [])),
                })
            except Exception as exc:
                mesh_rows.append({
                    "group": group.index,
                    "status": f"failed: {exc}",
                    "obj": "",
                    "manifest": "",
                    "metadata_offset": group.metadata_offset,
                    "index_size": group.index_size,
                    "vertex_size": group.vertex_size,
                    "submesh_count": "",
                })
        write_csv(char_out / "model_groups.csv", list(mesh_rows[0]), mesh_rows)

        primary_rig = tool.primary_bone_sequence(data, names)
        (char_out / "skeleton.json").write_text(
            json.dumps({
                "primary_rig": primary_rig,
                "all_bone_sequences": tool.find_bone_sequences(data, names),
            }, indent=2) + "\n", encoding="utf-8"
        )

        manifest = {
            "character": character,
            "source_data": str(source_data.resolve()),
            "source_dict": str(source_dict.resolve()),
            "data_sha256": sha256(data),
            "dict_sha256": sha256(dict_blob),
            "version": f"0x{header.version:X}",
            "root_resource_count": header.root_count,
            "instruction_count": len(instructions),
            "segments": segment_rows,
            "resolved_hash_occurrence_count": len(occurrence_rows),
            "unique_resolved_name_count": len(unique_names),
            "ascii_string_count": len(string_rows),
            "texture_count": texture_report["texture_count"],
            "model_group_count": len(mesh_rows),
            "primary_bone_count": primary_rig["bone_count"] if primary_rig else None,
            "limitations": [
                "Root resources are VM-constructed objects, not conventional named member files.",
                "Unknown resource families are preserved in raw segments and instruction inventory.",
                "OBJ export covers positions and topology, not UVs, weights, or animations.",
            ],
        }
        (char_out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        comparison[character] = manifest

    (OUT / "comparison_summary.json").write_text(
        json.dumps(comparison, indent=2) + "\n", encoding="utf-8"
    )


if __name__ == "__main__":
    main()
