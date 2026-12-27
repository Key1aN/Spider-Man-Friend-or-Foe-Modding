#!/usr/bin/env python3
"""Read-only research tool for Spider-Man: Friend or Foe PC .data/.dict pairs.

Current capabilities:
  * validate and describe the 0x50-byte .dict header
  * expose the 12-byte dictionary instruction stream
  * parse art/hashid.bin into hash -> resource-name mappings
  * locate, name, and losslessly extract embedded DDS textures
  * emit manifests containing offsets, sizes, hashes, and descriptor evidence

The tool intentionally does not modify or repack game archives yet.
"""

from __future__ import annotations

import argparse
import collections
import dataclasses
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import sys
from typing import Iterable, Iterator


DICT_MAGIC = 0xA9F32458
DICT_HEADER_SIZE = 0x50
DICT_INSTRUCTION_SIZE = 12
DDS_MAGIC = b"DDS "
DDS_HEADER_SIZE = 128


class FormatError(ValueError):
    """Raised when an input does not match the confirmed FoF format."""


@dataclasses.dataclass(frozen=True)
class Segment:
    index: int
    offset: int
    size: int
    alignment: int

    @property
    def end(self) -> int:
        return self.offset + self.size


@dataclasses.dataclass(frozen=True)
class DictHeader:
    magic: int
    version: int
    root_count: int
    data_size: int
    segments: tuple[Segment, ...]
    instruction_count: int


@dataclasses.dataclass(frozen=True)
class DictInstruction:
    index: int
    opcode: int
    argument: int
    value: int

    @property
    def family(self) -> int:
        return (self.opcode >> 8) & 0xFFFF

    @property
    def operation(self) -> int:
        return self.opcode & 0xFF

    @property
    def high_byte(self) -> int:
        return self.opcode >> 24


@dataclasses.dataclass(frozen=True)
class DDSInfo:
    offset: int
    segment_index: int
    size: int
    width: int
    height: int
    mip_count: int
    fourcc: str
    pixel_format_flags: int
    bits_per_pixel: int


@dataclasses.dataclass(frozen=True)
class DescriptorCandidate:
    descriptor_offset: int
    block_base: int
    dds_offset: int
    resource_hash: int
    resource_name: str


@dataclasses.dataclass(frozen=True)
class MeshGroup:
    index: int
    metadata_offset: int
    metadata_size: int
    index_offset: int
    index_size: int
    vertex_offset: int
    vertex_size: int
    pointer_offset: int
    pointer_size: int
    header_offset: int
    header_size: int


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def parse_dict_bytes(data: bytes) -> tuple[DictHeader, list[DictInstruction]]:
    if len(data) < DICT_HEADER_SIZE:
        raise FormatError(f"dictionary is only {len(data)} bytes")
    if (len(data) - DICT_HEADER_SIZE) % DICT_INSTRUCTION_SIZE:
        raise FormatError("dictionary body is not divisible into 12-byte instructions")

    magic, version, root_count, data_size = struct.unpack_from("<4I", data, 0)
    if magic != DICT_MAGIC:
        raise FormatError(f"unexpected dictionary magic 0x{magic:08X}")

    segments: list[Segment] = []
    physical_offset = 0
    for index in range(8):
        size, alignment = struct.unpack_from("<2I", data, 0x10 + index * 8)
        segments.append(Segment(index, physical_offset, size, alignment))
        physical_offset += size

    if physical_offset != data_size:
        raise FormatError(
            f"segment sizes total 0x{physical_offset:X}, header says 0x{data_size:X}"
        )

    instructions = [
        DictInstruction(i, *struct.unpack_from("<3I", data, offset))
        for i, offset in enumerate(
            range(DICT_HEADER_SIZE, len(data), DICT_INSTRUCTION_SIZE)
        )
    ]
    header = DictHeader(
        magic=magic,
        version=version,
        root_count=root_count,
        data_size=data_size,
        segments=tuple(segments),
        instruction_count=len(instructions),
    )
    return header, instructions


def parse_hashid_bytes(data: bytes) -> dict[int, str]:
    if len(data) < 4:
        raise FormatError("hashid.bin is too small")
    count = u32(data, 0)
    string_base = 4 + count * 8
    if string_base > len(data):
        raise FormatError("hashid.bin table extends beyond the file")

    names: dict[int, str] = {}
    for index in range(count):
        resource_hash, relative_offset = struct.unpack_from("<2I", data, 4 + index * 8)
        start = string_base + relative_offset
        if start >= len(data):
            raise FormatError(f"hashid.bin entry {index} has an invalid string offset")
        end = data.find(b"\0", start)
        if end < 0:
            raise FormatError(f"hashid.bin entry {index} has no string terminator")
        names[resource_hash] = data[start:end].decode("utf-8", "replace")
    return names


def find_bone_sequences(
    data: bytes, names: dict[int, str], minimum_length: int = 8
) -> list[dict[str, object]]:
    """Locate contiguous arrays of hashed Biped bone names.

    Character archives store their primary skeleton name table as consecutive
    32-bit hashes beginning with ``bip01``. Animation and physics data can
    contain shorter repeated subsets, so callers can select the longest
    sequence as the primary rig candidate.
    """
    sequences: list[dict[str, object]] = []
    offset = 0
    while offset + 4 <= len(data):
        start = offset
        bone_names: list[str] = []
        while offset + 4 <= len(data):
            name = names.get(u32(data, offset))
            if name is None or not name.lower().startswith("bip01"):
                break
            bone_names.append(name)
            offset += 4
        if len(bone_names) >= minimum_length:
            sequences.append(
                {
                    "offset": start,
                    "offset_hex": f"0x{start:X}",
                    "bone_count": len(bone_names),
                    "bones": bone_names,
                }
            )
        offset = max(offset, start + 4)
    return sequences


def primary_bone_sequence(data: bytes, names: dict[int, str]) -> dict[str, object] | None:
    sequences = find_bone_sequences(data, names)
    rooted = [
        item
        for item in sequences
        if item["bones"] and str(item["bones"][0]).lower() == "bip01"
    ]
    return max(rooted, key=lambda item: int(item["bone_count"]), default=None)


def find_mesh_groups(instructions: list[DictInstruction]) -> list[MeshGroup]:
    """Decode PC model-buffer locations from the confirmed 0x01B0 records."""
    groups: list[MeshGroup] = []
    for index, item in enumerate(instructions):
        if item.opcode != 0x8201B000:
            continue
        records: dict[int, DictInstruction] = {}
        for candidate in instructions[index + 1 : index + 12]:
            if candidate.high_byte not in {0x02, 0x12} or candidate.family != 0x01B0:
                break
            records[candidate.operation] = candidate
        required = {0x04, 0x05, 0x06, 0x07, 0x16}
        if not required.issubset(records):
            continue
        groups.append(
            MeshGroup(
                index=len(groups),
                metadata_offset=records[0x16].value,
                metadata_size=records[0x16].argument,
                index_offset=records[0x07].value,
                index_size=records[0x07].argument,
                vertex_offset=records[0x06].value,
                vertex_size=records[0x06].argument,
                pointer_offset=records[0x05].value,
                pointer_size=records[0x05].argument,
                header_offset=records[0x04].value,
                header_size=records[0x04].argument,
            )
        )
    return groups


def extract_obj(
    data_path: Path,
    output_path: Path,
    dict_path: Path | None,
    hashid_path: Path | None,
    group_index: int,
) -> dict[str, object]:
    data, _, instructions, names, _, _ = load_archive(
        data_path, dict_path, hashid_path
    )
    groups = find_mesh_groups(instructions)
    if not 0 <= group_index < len(groups):
        raise FormatError(
            f"mesh group {group_index} does not exist; archive has {len(groups)} groups"
        )
    group = groups[group_index]
    if group.header_size % 0x38:
        raise FormatError("mesh header block is not divisible by 0x38")

    output_path.parent.mkdir(parents=True, exist_ok=True)
    lines = [f"# Extracted from {data_path.name}, mesh group {group_index}"]
    manifest_meshes: list[dict[str, object]] = []
    vertex_base = 1

    for mesh_index, header_offset in enumerate(
        range(group.header_offset, group.header_offset + group.header_size, 0x38)
    ):
        fields = struct.unpack_from("<14I", data, header_offset)
        index_relative, index_count, packed_vertex = fields[0:3]
        pointer_relative = fields[3]
        material_hash = fields[4]
        mesh_hash = fields[5]
        vertex_count = packed_vertex & 0xFFFF
        vertex_flags = packed_vertex >> 16
        pointer_record = group.pointer_offset + pointer_relative
        if pointer_record + 8 > group.pointer_offset + group.pointer_size:
            raise FormatError(f"mesh {mesh_index} position pointer is out of range")
        position_relative, position_format = struct.unpack_from(
            "<2I", data, pointer_record
        )
        if position_format != 0x00010C67:
            raise FormatError(
                f"mesh {mesh_index} has unsupported position stream 0x{position_format:X}"
            )
        position_start = group.vertex_offset + position_relative
        position_end = position_start + vertex_count * 12
        index_start = group.index_offset + index_relative
        index_end = index_start + index_count * 2
        if position_end > group.vertex_offset + group.vertex_size:
            raise FormatError(f"mesh {mesh_index} position stream is out of range")
        if index_end > group.index_offset + group.index_size:
            raise FormatError(f"mesh {mesh_index} index stream is out of range")

        mesh_name = names.get(mesh_hash, f"mesh_{mesh_hash:08X}")
        material_name = names.get(material_hash, f"material_{material_hash:08X}")
        safe_name = _UNSAFE_COMPONENT.sub("_", mesh_name.replace("/", "_"))
        lines.extend([f"o {safe_name}", f"# material {material_name}"])
        for vertex in range(vertex_count):
            x, y, z = struct.unpack_from("<3f", data, position_start + vertex * 12)
            lines.append(f"v {x:.9g} {y:.9g} {z:.9g}")

        indices = struct.unpack_from(f"<{index_count}H", data, index_start)
        face_count = 0
        for triangle in range(2, len(indices)):
            a, b, c = indices[triangle - 2 : triangle + 1]
            if triangle & 1:
                a, b = b, a
            if a == b or b == c or a == c:
                continue
            if max(a, b, c) >= vertex_count:
                raise FormatError(f"mesh {mesh_index} has an out-of-range index")
            lines.append(
                f"f {vertex_base + a} {vertex_base + b} {vertex_base + c}"
            )
            face_count += 1

        manifest_meshes.append(
            {
                "index": mesh_index,
                "name": mesh_name,
                "name_hash": f"0x{mesh_hash:08X}",
                "material": material_name,
                "material_hash": f"0x{material_hash:08X}",
                "vertex_count": vertex_count,
                "vertex_flags": f"0x{vertex_flags:04X}",
                "index_count": index_count,
                "face_count": face_count,
                "position_offset": position_start,
            }
        )
        vertex_base += vertex_count

    output_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return {
        "source": str(data_path.resolve()),
        "output": str(output_path.resolve()),
        "group": dataclasses.asdict(group),
        "meshes": manifest_meshes,
    }


def printable_fourcc(value: int) -> str:
    raw = struct.pack("<I", value)
    if all(0x20 <= byte <= 0x7E for byte in raw):
        return raw.decode("ascii")
    return f"0x{value:08X}"


def _compressed_block_size(fourcc: int) -> int | None:
    block8 = {
        int.from_bytes(b"DXT1", "little"),
        int.from_bytes(b"ATI1", "little"),
        int.from_bytes(b"BC4U", "little"),
        int.from_bytes(b"BC4S", "little"),
    }
    block16 = {
        int.from_bytes(code, "little")
        for code in (b"DXT2", b"DXT3", b"DXT4", b"DXT5", b"ATI2", b"BC5U", b"BC5S")
    }
    if fourcc in block8:
        return 8
    if fourcc in block16:
        return 16
    return None


def parse_dds_at(data: bytes, offset: int, limit: int) -> DDSInfo | None:
    if offset < 0 or offset + DDS_HEADER_SIZE > limit:
        return None
    if data[offset : offset + 4] != DDS_MAGIC or u32(data, offset + 4) != 124:
        return None

    flags = u32(data, offset + 8)
    height = u32(data, offset + 12)
    width = u32(data, offset + 16)
    depth = u32(data, offset + 24)
    mip_count = max(1, u32(data, offset + 28))
    pixel_format_size = u32(data, offset + 76)
    pixel_format_flags = u32(data, offset + 80)
    fourcc_value = u32(data, offset + 84)
    bits_per_pixel = u32(data, offset + 88)
    caps2 = u32(data, offset + 112)

    if pixel_format_size != 32 or not (1 <= width <= 16384 and 1 <= height <= 16384):
        return None
    if mip_count > 32:
        return None

    block_size = _compressed_block_size(fourcc_value)
    if block_size is None and fourcc_value != 0:
        # FoF is a DirectX 9 title. Unknown numeric/FourCC formats are not carved
        # because guessing their byte length risks swallowing the next resource.
        return None
    if block_size is None and not (1 <= bits_per_pixel <= 128):
        return None

    is_volume = bool(flags & 0x00800000) and depth > 0
    face_flags = (0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000)
    if caps2 & 0x200:
        face_count = sum(bool(caps2 & flag) for flag in face_flags) or 6
    else:
        face_count = 1

    payload_size = 0
    mip_width, mip_height = width, height
    mip_depth = max(1, depth) if is_volume else 1
    for _ in range(mip_count):
        if block_size is not None:
            level_size = (
                max(1, (mip_width + 3) // 4)
                * max(1, (mip_height + 3) // 4)
                * block_size
            )
        else:
            level_size = ((mip_width * bits_per_pixel + 7) // 8) * mip_height
        payload_size += level_size * mip_depth
        mip_width = max(1, mip_width // 2)
        mip_height = max(1, mip_height // 2)
        mip_depth = max(1, mip_depth // 2)

    size = DDS_HEADER_SIZE + payload_size * face_count
    if offset + size > limit:
        return None

    return DDSInfo(
        offset=offset,
        segment_index=-1,
        size=size,
        width=width,
        height=height,
        mip_count=mip_count,
        fourcc=printable_fourcc(fourcc_value),
        pixel_format_flags=pixel_format_flags,
        bits_per_pixel=bits_per_pixel,
    )


def find_dds(data: bytes, segments: Iterable[Segment]) -> list[DDSInfo]:
    found: list[DDSInfo] = []
    for segment in segments:
        if not segment.size:
            continue
        cursor = segment.offset
        while cursor < segment.end:
            candidate_offset = data.find(DDS_MAGIC, cursor, segment.end)
            if candidate_offset < 0:
                break
            info = parse_dds_at(data, candidate_offset, segment.end)
            if info is None:
                cursor = candidate_offset + 4
                continue
            found.append(dataclasses.replace(info, segment_index=segment.index))
            cursor = candidate_offset + info.size
    return found


def descriptor_candidates(
    data: bytes,
    segments: Iterable[Segment],
    textures: list[DDSInfo],
    names: dict[int, str],
) -> dict[int, list[DescriptorCandidate]]:
    """Find serialized 0x20-byte texture records that point at DDS resources."""
    by_signature: dict[tuple[int, int, int, int], list[DDSInfo]] = collections.defaultdict(list)
    for texture in textures:
        by_signature[
            (texture.segment_index, texture.width, texture.height, texture.size)
        ].append(texture)

    result: dict[int, list[DescriptorCandidate]] = collections.defaultdict(list)
    if not names:
        return result

    for segment in segments:
        segment_textures = [item for item in textures if item.segment_index == segment.index]
        if not segment_textures:
            continue
        scan_end = max(item.offset for item in segment_textures)
        for descriptor_offset in range(segment.offset, max(segment.offset, scan_end - 31), 4):
            resource_hash = u32(data, descriptor_offset)
            resource_name = names.get(resource_hash)
            if resource_name is None:
                continue
            packed_dimensions = u32(data, descriptor_offset + 4)
            width = packed_dimensions & 0xFFFF
            height = packed_dimensions >> 16
            relative_offset = u32(data, descriptor_offset + 20)
            resource_size = u32(data, descriptor_offset + 24)

            matching = by_signature.get(
                (segment.index, width, height, resource_size), ()
            )
            for texture in matching:
                block_base = texture.offset - relative_offset
                if not (descriptor_offset + 32 <= block_base <= texture.offset):
                    continue
                if block_base < segment.offset or block_base >= segment.end:
                    continue
                if block_base & 3:
                    continue
                result[texture.offset].append(
                    DescriptorCandidate(
                        descriptor_offset=descriptor_offset,
                        block_base=block_base,
                        dds_offset=texture.offset,
                        resource_hash=resource_hash,
                        resource_name=resource_name,
                    )
                )
    return result


def select_descriptors(
    candidate_map: dict[int, list[DescriptorCandidate]],
) -> dict[int, tuple[DescriptorCandidate, str]]:
    base_frequency: collections.Counter[tuple[int, int]] = collections.Counter()
    for candidates in candidate_map.values():
        for candidate in candidates:
            base_frequency[(candidate.block_base, candidate.resource_hash)] += 0
            base_frequency[(candidate.block_base, -1)] += 1

    selected: dict[int, tuple[DescriptorCandidate, str]] = {}
    for dds_offset, candidates in candidate_map.items():
        if not candidates:
            continue

        def score(candidate: DescriptorCandidate) -> tuple[int, int, int, int]:
            group_size = base_frequency[(candidate.block_base, -1)]
            gap = candidate.block_base - (candidate.descriptor_offset + 32)
            immediate = int(0 <= gap <= 0x40)
            return (group_size, immediate, -gap, candidate.descriptor_offset)

        winner = max(candidates, key=score)
        group_size = base_frequency[(winner.block_base, -1)]
        gap = winner.block_base - (winner.descriptor_offset + 32)
        if group_size >= 2:
            confidence = "high"
        elif len(candidates) == 1 and 0 <= gap <= 0x40:
            confidence = "high"
        elif len(candidates) == 1:
            confidence = "medium"
        else:
            confidence = "low"
        selected[dds_offset] = (winner, confidence)
    return selected


def locate_hashid(data_path: Path, explicit: Path | None) -> Path | None:
    if explicit is not None:
        return explicit
    for parent in (data_path.parent, *data_path.parents):
        candidate = parent / "hashid.bin"
        if candidate.is_file():
            return candidate
        candidate = parent / "art" / "hashid.bin"
        if candidate.is_file():
            return candidate
    return None


def load_archive(
    data_path: Path,
    dict_path: Path | None,
    hashid_path: Path | None,
) -> tuple[
    bytes,
    DictHeader,
    list[DictInstruction],
    dict[int, str],
    Path,
    Path | None,
]:
    data_path = data_path.resolve()
    dict_path = (dict_path or data_path.with_suffix(".dict")).resolve()
    if not data_path.is_file():
        raise FormatError(f"data file not found: {data_path}")
    if not dict_path.is_file():
        raise FormatError(f"matching dictionary not found: {dict_path}")

    data = data_path.read_bytes()
    header, instructions = parse_dict_bytes(dict_path.read_bytes())
    if len(data) != header.data_size:
        raise FormatError(
            f"data file is 0x{len(data):X} bytes, dictionary expects 0x{header.data_size:X}"
        )

    resolved_hashid = locate_hashid(data_path, hashid_path)
    names = parse_hashid_bytes(resolved_hashid.read_bytes()) if resolved_hashid else {}
    return data, header, instructions, names, dict_path, resolved_hashid


def archive_report(
    data_path: Path,
    dict_path: Path | None = None,
    hashid_path: Path | None = None,
) -> dict[str, object]:
    data, header, instructions, names, resolved_dict, resolved_hashid = load_archive(
        data_path, dict_path, hashid_path
    )
    textures = find_dds(data, header.segments)
    selected = select_descriptors(
        descriptor_candidates(data, header.segments, textures, names)
    )
    bone_sequences = find_bone_sequences(data, names)
    primary_rig = primary_bone_sequence(data, names)

    high_bytes = collections.Counter(item.high_byte for item in instructions)
    families = collections.Counter(item.family for item in instructions)
    operations = collections.Counter(item.operation for item in instructions)

    texture_rows: list[dict[str, object]] = []
    for texture in textures:
        selected_item = selected.get(texture.offset)
        descriptor, confidence = selected_item if selected_item else (None, None)
        blob = data[texture.offset : texture.offset + texture.size]
        texture_rows.append(
            {
                "offset": texture.offset,
                "offset_hex": f"0x{texture.offset:X}",
                "segment": texture.segment_index,
                "size": texture.size,
                "width": texture.width,
                "height": texture.height,
                "mip_count": texture.mip_count,
                "fourcc": texture.fourcc,
                "sha256": sha256_bytes(blob),
                "resource_hash": (
                    f"0x{descriptor.resource_hash:08X}" if descriptor else None
                ),
                "resource_name": descriptor.resource_name if descriptor else None,
                "descriptor_offset": descriptor.descriptor_offset if descriptor else None,
                "descriptor_offset_hex": (
                    f"0x{descriptor.descriptor_offset:X}" if descriptor else None
                ),
                "block_base": descriptor.block_base if descriptor else None,
                "block_base_hex": (
                    f"0x{descriptor.block_base:X}" if descriptor else None
                ),
                "name_confidence": confidence,
            }
        )

    return {
        "format": "Spider-Man Friend or Foe PC data/dict research manifest",
        "tool_version": "0.1.0",
        "source": {
            "data_file": str(data_path.resolve()),
            "dict_file": str(resolved_dict),
            "hashid_file": str(resolved_hashid) if resolved_hashid else None,
            "data_sha256": sha256_bytes(data),
        },
        "dictionary": {
            "magic": f"0x{header.magic:08X}",
            "version": f"0x{header.version:X}",
            "root_count": header.root_count,
            "data_size": header.data_size,
            "instruction_count": header.instruction_count,
            "segments": [dataclasses.asdict(segment) for segment in header.segments],
            "opcode_high_bytes": {
                f"0x{key:02X}": value for key, value in high_bytes.most_common()
            },
            "opcode_families": {
                f"0x{key:04X}": value for key, value in families.most_common()
            },
            "opcode_operations": {
                f"0x{key:02X}": value for key, value in operations.most_common()
            },
        },
        "hash_name_count": len(names),
        "texture_count": len(texture_rows),
        "named_texture_count": sum(bool(row["resource_name"]) for row in texture_rows),
        "textures": texture_rows,
        "bone_sequences": bone_sequences,
        "primary_rig": primary_rig,
    }


_UNSAFE_COMPONENT = re.compile(r"[^A-Za-z0-9._ #+()\[\]-]+")


def safe_resource_path(name: str) -> Path:
    parts: list[str] = []
    for raw_part in name.replace("\\", "/").split("/"):
        part = _UNSAFE_COMPONENT.sub("_", raw_part).strip(" .")
        if not part or part in {".", ".."}:
            part = "unnamed"
        parts.append(part)
    return Path(*parts)


def extract_textures(
    data_path: Path,
    output_dir: Path,
    dict_path: Path | None,
    hashid_path: Path | None,
) -> dict[str, object]:
    data, _, _, _, _, _ = load_archive(data_path, dict_path, hashid_path)
    report = archive_report(data_path, dict_path, hashid_path)
    output_dir.mkdir(parents=True, exist_ok=True)
    used_paths: set[Path] = set()

    for row in report["textures"]:  # type: ignore[index]
        assert isinstance(row, dict)
        offset = int(row["offset"])
        size = int(row["size"])
        resource_name = row.get("resource_name")
        if isinstance(resource_name, str) and resource_name:
            relative = safe_resource_path(resource_name)
            relative = relative.with_name(relative.name + ".dds")
        else:
            relative = Path("unnamed") / f"texture_0x{offset:08X}.dds"
        if relative in used_paths:
            relative = relative.with_name(
                f"{relative.stem}__0x{offset:08X}{relative.suffix}"
            )
        used_paths.add(relative)
        destination = output_dir / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(data[offset : offset + size])
        row["output_file"] = relative.as_posix()

    manifest_path = output_dir / "manifest.json"
    manifest_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


def report_summary(report: dict[str, object]) -> str:
    dictionary = report["dictionary"]
    assert isinstance(dictionary, dict)
    source = report["source"]
    assert isinstance(source, dict)
    segments = dictionary["segments"]
    assert isinstance(segments, list)
    lines = [
        f"Data: {source['data_file']}",
        f"Dictionary: {source['dict_file']}",
        f"Version: {dictionary['version']}",
        f"Root resources: {dictionary['root_count']}",
        f"Dictionary instructions: {dictionary['instruction_count']}",
        f"Data size: 0x{int(dictionary['data_size']):X}",
        "Segments:",
    ]
    for item in segments:
        assert isinstance(item, dict)
        lines.append(
            "  "
            f"{item['index']}: offset=0x{int(item['offset']):X} "
            f"size=0x{int(item['size']):X} alignment=0x{int(item['alignment']):X}"
        )
    lines.extend(
        [
            f"Hash names loaded: {report['hash_name_count']}",
            f"DDS textures: {report['texture_count']}",
            f"Named DDS textures: {report['named_texture_count']}",
        ]
    )
    return "\n".join(lines)


def parse_path(value: str) -> Path:
    return Path(os.path.expanduser(value))


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Analyze Spider-Man: Friend or Foe PC .data/.dict resources"
    )
    subparsers = parser.add_subparsers(dest="command", required=True)

    info = subparsers.add_parser("info", help="inspect one matching .data/.dict pair")
    info.add_argument("data", type=parse_path)
    info.add_argument("--dict", dest="dict_path", type=parse_path)
    info.add_argument("--hashid", type=parse_path)
    info.add_argument("--json", dest="json_path", type=parse_path)

    extract = subparsers.add_parser(
        "extract-textures", help="losslessly extract embedded DDS textures"
    )
    extract.add_argument("data", type=parse_path)
    extract.add_argument("--dict", dest="dict_path", type=parse_path)
    extract.add_argument("--hashid", type=parse_path)
    extract.add_argument("-o", "--output", required=True, type=parse_path)

    opcodes = subparsers.add_parser(
        "dict-ops", help="print raw 12-byte dictionary instructions"
    )
    opcodes.add_argument("dict", type=parse_path)
    opcodes.add_argument("--start", type=int, default=0)
    opcodes.add_argument("--count", type=int)

    rigs = subparsers.add_parser(
        "compare-rigs", help="compare primary hashed Biped skeleton name tables"
    )
    rigs.add_argument("source", type=parse_path)
    rigs.add_argument("candidates", nargs="+", type=parse_path)
    rigs.add_argument("--hashid", required=True, type=parse_path)

    obj = subparsers.add_parser(
        "extract-obj", help="extract a native PC mesh group to Wavefront OBJ"
    )
    obj.add_argument("data", type=parse_path)
    obj.add_argument("--dict", dest="dict_path", type=parse_path)
    obj.add_argument("--hashid", required=True, type=parse_path)
    obj.add_argument("--group", type=int, default=0)
    obj.add_argument("-o", "--output", required=True, type=parse_path)

    scan = subparsers.add_parser(
        "scan", help="scan every valid .data/.dict pair beneath a directory"
    )
    scan.add_argument("root", type=parse_path)
    scan.add_argument("--hashid", type=parse_path)
    scan.add_argument("-o", "--output", required=True, type=parse_path)
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        if args.command == "info":
            report = archive_report(args.data, args.dict_path, args.hashid)
            print(report_summary(report))
            if args.json_path:
                args.json_path.parent.mkdir(parents=True, exist_ok=True)
                args.json_path.write_text(
                    json.dumps(report, indent=2) + "\n", encoding="utf-8"
                )
            return 0

        if args.command == "extract-textures":
            report = extract_textures(
                args.data, args.output, args.dict_path, args.hashid
            )
            print(report_summary(report))
            print(f"Manifest: {(args.output / 'manifest.json').resolve()}")
            return 0

        if args.command == "dict-ops":
            header, instructions = parse_dict_bytes(args.dict.read_bytes())
            start = max(0, args.start)
            stop = len(instructions) if args.count is None else start + max(0, args.count)
            print(
                f"version=0x{header.version:X} roots={header.root_count} "
                f"instructions={header.instruction_count}"
            )
            print("index  opcode    argument  value     hi family op")
            for item in instructions[start:stop]:
                print(
                    f"{item.index:05d}  {item.opcode:08X}  {item.argument:08X}  "
                    f"{item.value:08X}  {item.high_byte:02X} {item.family:04X} {item.operation:02X}"
                )
            return 0

        if args.command == "compare-rigs":
            names = parse_hashid_bytes(args.hashid.read_bytes())

            def load_rig(path: Path) -> list[str]:
                item = primary_bone_sequence(path.read_bytes(), names)
                if item is None:
                    raise FormatError(f"no Biped skeleton sequence found in {path}")
                return list(item["bones"])

            source_bones = load_rig(args.source)
            source_set = set(source_bones)
            print(f"Source: {args.source} ({len(source_bones)} bones)")
            print("candidate  bones  common  missing  extra  similarity")
            rows = []
            for candidate in args.candidates:
                candidate_bones = load_rig(candidate)
                candidate_set = set(candidate_bones)
                common = source_set & candidate_set
                union = source_set | candidate_set
                rows.append(
                    (
                        len(common) / len(union),
                        candidate,
                        candidate_bones,
                        sorted(source_set - candidate_set),
                        sorted(candidate_set - source_set),
                    )
                )
            for similarity, candidate, candidate_bones, missing, extra in sorted(
                rows, reverse=True, key=lambda item: item[0]
            ):
                print(
                    f"{candidate.name:18} {len(candidate_bones):5} "
                    f"{len(source_set & set(candidate_bones)):7} {len(missing):8} "
                    f"{len(extra):6} {similarity:10.3f}"
                )
                if missing:
                    print("  source-only: " + ", ".join(missing))
                if extra:
                    print("  candidate-only: " + ", ".join(extra))
            return 0

        if args.command == "extract-obj":
            report = extract_obj(
                args.data,
                args.output,
                args.dict_path,
                args.hashid,
                args.group,
            )
            manifest = args.output.with_suffix(args.output.suffix + ".json")
            manifest.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
            print(
                f"Extracted {len(report['meshes'])} meshes to {args.output.resolve()}"
            )
            print(f"Manifest: {manifest.resolve()}")
            return 0

        if args.command == "scan":
            reports: list[dict[str, object]] = []
            failures: list[dict[str, str]] = []
            for data_path in sorted(args.root.rglob("*.data")):
                if not data_path.with_suffix(".dict").is_file():
                    continue
                try:
                    reports.append(archive_report(data_path, None, args.hashid))
                except (OSError, FormatError) as error:
                    failures.append({"file": str(data_path), "error": str(error)})
            result = {
                "tool_version": "0.1.0",
                "archive_count": len(reports),
                "texture_count": sum(int(item["texture_count"]) for item in reports),
                "named_texture_count": sum(
                    int(item["named_texture_count"]) for item in reports
                ),
                "archives": reports,
                "failures": failures,
            }
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
            print(
                f"Scanned {len(reports)} archives: {result['texture_count']} DDS, "
                f"{result['named_texture_count']} named, {len(failures)} failures"
            )
            print(f"Manifest: {args.output.resolve()}")
            return 1 if failures else 0

        raise AssertionError(f"unknown command {args.command}")
    except (OSError, FormatError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
