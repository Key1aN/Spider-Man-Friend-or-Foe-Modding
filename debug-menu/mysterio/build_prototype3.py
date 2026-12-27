from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import sys


PROJECT = Path(__file__).resolve().parents[2]
TOOLKIT = PROJECT / "fof-research-toolkit"
sys.path.insert(0, str(TOOLKIT))

from fof_tool import FormatError, find_mesh_groups, load_archive  # noqa: E402


ART = PROJECT / "Game Files" / "Spider-Man - Friend or Foe" / "art"
CHARACTERS = ART / "characters"
MOD = Path(__file__).resolve().parent
SOURCE = CHARACTERS / "mysterio.data"
TARGET = CHARACTERS / "goblin2.data"
TARGET_DICT = CHARACTERS / "goblin2.dict"
HASHID = ART / "hashid.bin"
BUILT = MOD / "built" / "goblin2.data"
BUILT_DICT = MOD / "built" / "goblin2.dict"
BACKUP = MOD / "originals" / "goblin2.data"
BACKUP_DICT = MOD / "originals" / "goblin2.dict"
EFFECTS_INI = PROJECT / "Game Files" / "Spider-Man - Friend or Foe" / "ini" / "CustomEffects" / "Characters.ini"

RAZORBAT_RETAIL = (
    'Geometry = "pumpkinrazor_goblin2/pumpkinrazor"',
    "GeometryRotationPerSecond = 6.0",
)
RAZORBAT_MYSTERIO = (
    'Geometry = "mysterioshot/shot"',
    "GeometryRotationPerSecond = 20.0",
)
RAZORBAT_MYSTERIO_FLAGS = (
    "ScaleToGameplay = true",
    "IsAdditive = 1",
)

EXPECTED = {
    SOURCE: "9901f47c6ba06e6b417b18f5a97340e946e1099622ef1bac06d93a308451d756",
    TARGET: "68c52360acfe195284b7dc0debec12aea1f389ebfe4bd9ac79727ae6387eb898",
    TARGET_DICT: "8993b9ab76298ed3d14c27c9c8d0c49a069d7781f44cee8e2c2f8224d9c17323",
}

# The standalone dome uses a renderer layout that crashes when inserted as an
# unskinned mesh into the skinned primary group. Keep the experimental merge
# code available while shipping the stable colored-body build.
INCLUDE_EXPERIMENTAL_HELMET_MERGE = False

# Collapsing the missing cape-chain bones onto torso/clavicle bones makes the
# cape form large rigid strips in motion. Preserve its authored palette until
# the carrier has compatible cape bones or the weights are properly retargeted.
INCLUDE_EXPERIMENTAL_CAPE_COLLAPSE = False


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def set_razorbat_presentation(enabled: bool) -> None:
    """Switch only Goblin2's Razor Bat presentation, preserving other INI edits."""
    original = EFFECTS_INI.read_bytes()
    text = original.decode("utf-8")
    section_start = text.find("[Goblin2/RazorBat]")
    section_end = text.find("[", section_start + 1)
    if section_start < 0 or section_end < 0:
        raise SystemExit("Goblin2 Razor Bat INI section was not found")
    before, section, after = (
        text[:section_start], text[section_start:section_end], text[section_end:]
    )
    source = RAZORBAT_RETAIL if enabled else RAZORBAT_MYSTERIO
    replacement = RAZORBAT_MYSTERIO if enabled else RAZORBAT_RETAIL
    for old, new in zip(source, replacement):
        count = section.count(old)
        if count == 0 and new in section:
            continue
        if count != 1:
            raise SystemExit(
                f"Refusing ambiguous Characters.ini edit for {old!r}: found {count}"
            )
        section = section.replace(old, new, 1)
    if enabled:
        missing_flags = [flag for flag in RAZORBAT_MYSTERIO_FLAGS if flag not in section]
        if missing_flags:
            anchor = RAZORBAT_MYSTERIO[1]
            section = section.replace(
                anchor,
                anchor + "\r\n" + "\r\n".join(missing_flags),
                1,
            )
    else:
        for flag in RAZORBAT_MYSTERIO_FLAGS:
            section = section.replace(flag + "\r\n", "")
            section = section.replace(flag + "\n", "")
    updated = (before + section + after).encode("utf-8")
    if updated != original:
        EFFECTS_INI.write_bytes(updated)


def require_retail_inputs(target_input: Path, target_dict_input: Path) -> None:
    inputs = {
        SOURCE: EXPECTED[SOURCE],
        target_input: EXPECTED[TARGET],
        target_dict_input: EXPECTED[TARGET_DICT],
    }
    for path, expected in inputs.items():
        actual = digest(path)
        if actual != expected:
            raise SystemExit(
                f"Refusing unexpected {path.name}: {actual}; expected {expected}"
            )


def palette(data: bytes, offset: int) -> list[int]:
    return list(struct.unpack_from("<64I", data, offset))


def stream_records(data: bytes, group, mesh_offset: int) -> dict[int, int]:
    fields = struct.unpack_from("<14I", data, mesh_offset)
    pointer_start = group.pointer_offset + fields[3]
    next_header = mesh_offset + 0x38
    if next_header < group.header_offset + group.header_size:
        pointer_end = group.pointer_offset + struct.unpack_from(
            "<14I", data, next_header
        )[3]
    else:
        pointer_end = group.pointer_offset + group.pointer_size
    if pointer_start > pointer_end or (pointer_end - pointer_start) % 8:
        raise FormatError("invalid vertex stream table")
    return {
        stream_format: stream_offset
        for stream_offset, stream_format in struct.iter_unpack(
            "<II", data[pointer_start:pointer_end]
        )
    }


def copy_block(output: bytearray, source: bytes, source_offset: int, source_size: int,
               target_offset: int, target_size: int, label: str) -> tuple[int, int]:
    if source_size > target_size:
        raise FormatError(f"{label} does not fit: 0x{source_size:X} > 0x{target_size:X}")
    output[target_offset:target_offset + target_size] = b"\0" * target_size
    output[target_offset:target_offset + source_size] = source[
        source_offset:source_offset + source_size
    ]
    return target_offset, target_offset + target_size


def build(
    include_full_rig: bool = False,
    include_hybrid_rig: bool = False,
    include_mysterio_shot: bool = False,
) -> dict[str, object]:
    if include_full_rig and include_hybrid_rig:
        raise FormatError("full-rig and hybrid-rig experiments are mutually exclusive")
    # Once a prototype is installed, continue rebuilding from the verified
    # retail backups rather than treating the installed mod as source data.
    target_input = BACKUP if BACKUP.is_file() else TARGET
    target_dict_input = BACKUP_DICT if BACKUP_DICT.is_file() else TARGET_DICT
    require_retail_inputs(target_input, target_dict_input)
    source, source_header, source_instructions, names, *_ = load_archive(
        SOURCE, None, HASHID
    )
    target, target_header, target_instructions, *_ = load_archive(
        target_input, target_dict_input, HASHID
    )
    source_group = find_mesh_groups(source_instructions)[0]
    target_group = find_mesh_groups(target_instructions)[0]
    source_helmet_group = find_mesh_groups(source_instructions)[6]
    source_shot_group = find_mesh_groups(source_instructions)[5]
    target_razorbat_group = find_mesh_groups(target_instructions)[1]

    combined_sizes = {
        0x16: source_group.metadata_size,
        0x07: source_group.index_size,
        0x06: source_group.vertex_size,
        0x05: source_group.pointer_size,
        0x04: source_group.header_size,
    }
    if INCLUDE_EXPERIMENTAL_HELMET_MERGE:
        combined_sizes = {
            0x16: source_group.metadata_size + source_helmet_group.metadata_size,
            0x07: source_group.index_size + source_helmet_group.index_size,
            0x06: source_group.vertex_size + source_helmet_group.vertex_size,
            0x05: source_group.pointer_size + source_helmet_group.pointer_size,
            0x04: source_group.header_size + source_helmet_group.header_size,
        }
    target_capacities = {
        0x16: target_group.metadata_size,
        0x07: target_group.index_size,
        0x06: target_group.vertex_size,
        0x05: target_group.pointer_size,
        0x04: target_group.header_size,
    }
    for operation, required in combined_sizes.items():
        if required > target_capacities[operation]:
            raise FormatError(
                f"body plus helmet block 0x{operation:02X} does not fit: "
                f"0x{required:X} > 0x{target_capacities[operation]:X}"
            )

    # The material block is not self-describing. Its B008 relocation recipe
    # must travel with it or the loader leaves each mesh's material pointer
    # null. Replace Goblin2's 11-entry recipe with Mysterio's 9-entry recipe,
    # then re-index every dictionary instruction reference after the splice.
    source_group_start = next(
        item.index for item in source_instructions
        if item.opcode == 0x8201B000
        and source_instructions[item.index + 1].value == source_group.metadata_offset
    )
    target_group_start = next(
        item.index for item in target_instructions
        if item.opcode == 0x8201B000
        and target_instructions[item.index + 1].value == target_group.metadata_offset
    )
    source_recipe_index = next(
        index for index in range(source_group_start, source_group_start + 24)
        if source_instructions[index].opcode == 0xB201B008
    )
    target_recipe_index = next(
        index for index in range(target_group_start, target_group_start + 24)
        if target_instructions[index].opcode == 0xB201B008
    )
    source_recipe_count = source_instructions[source_recipe_index].argument
    target_recipe_count = target_instructions[target_recipe_index].argument
    remove_start = target_recipe_index
    remove_end = target_recipe_index + 1 + target_recipe_count
    replacement = [
        (item.opcode, item.argument, item.value)
        for item in source_instructions[
            source_recipe_index:source_recipe_index + 1 + source_recipe_count
        ]
    ]
    replacement[0] = (
        replacement[0][0], replacement[0][1], target_recipe_index + 1
    )
    delta = len(replacement) - (remove_end - remove_start)
    rebuilt_instructions: list[tuple[int, int, int]] = []
    for index, item in enumerate(target_instructions):
        if index == remove_start:
            rebuilt_instructions.extend(replacement)
        if remove_start <= index < remove_end:
            continue
        value = item.value
        if item.high_byte & 0x80 and value >= remove_end:
            value += delta
        elif item.high_byte & 0x80 and remove_start <= value < remove_end:
            raise FormatError(
                f"instruction {index} points inside replaced material recipe"
            )
        rebuilt_instructions.append((item.opcode, item.argument, value))

    # Restrict the five model-buffer records to the transplanted source sizes.
    source_sizes = combined_sizes
    adjusted_group_start = target_group_start
    for index in range(adjusted_group_start + 1, adjusted_group_start + 8):
        opcode, argument, value = rebuilt_instructions[index]
        operation = opcode & 0xFF
        if operation in source_sizes:
            rebuilt_instructions[index] = (opcode, source_sizes[operation], value)

    # Reuse Goblin2's Razor Bat resource slots for Mysterio's authored boss
    # shot geometry. This preserves the playable projectile/controller path;
    # only the texture wrapper and model payload are transplanted. The INI
    # selects the new mesh by its original `mysterioshot/shot` hash.
    shot_copy_specs: list[tuple[str, int, int, int, int]] = []
    if include_mysterio_shot:
        source_shot_start = next(
            item.index for item in source_instructions
            if item.opcode == 0x8201B000
            and source_instructions[item.index + 1].value
            == source_shot_group.metadata_offset
        )
        target_razorbat_start_original = next(
            item.index for item in target_instructions
            if item.opcode == 0x8201B000
            and target_instructions[item.index + 1].value
            == target_razorbat_group.metadata_offset
        )
        target_razorbat_start = target_razorbat_start_original + delta
        source_shot_records = {
            source_instructions[index].operation: source_instructions[index]
            for index in range(source_shot_start + 1, source_shot_start + 8)
        }
        target_razorbat_records = {
            rebuilt_instructions[index][0] & 0xFF: index
            for index in range(target_razorbat_start + 1, target_razorbat_start + 8)
        }
        for operation, label in (
            (0x16, "Mysterio shot materials"),
            (0x07, "Mysterio shot indices"),
            (0x06, "Mysterio shot vertices"),
            (0x05, "Mysterio shot stream table"),
            (0x04, "Mysterio shot mesh headers"),
            (0x02, "Mysterio shot grouping table"),
            (0x03, "Mysterio shot group count"),
        ):
            source_record = source_shot_records[operation]
            target_index = target_razorbat_records[operation]
            opcode, target_capacity, target_offset = rebuilt_instructions[target_index]
            if source_record.argument > target_capacity:
                raise FormatError(
                    f"{label} does not fit: 0x{source_record.argument:X} > "
                    f"0x{target_capacity:X}"
                )
            rebuilt_instructions[target_index] = (
                opcode, source_record.argument, target_offset
            )
            shot_copy_specs.append((
                label, source_record.value, source_record.argument,
                target_offset, target_capacity,
            ))

        source_shot_texture_root = max(
            index for index in range(source_shot_start)
            if source_instructions[index].opcode == 0x8401B600
        )
        target_razorbat_texture_root_original = max(
            index for index in range(target_razorbat_start_original)
            if target_instructions[index].opcode == 0x8401B600
        )
        target_razorbat_texture_root = (
            target_razorbat_texture_root_original + delta
        )
        source_shot_texture_records = {
            source_instructions[index].operation: source_instructions[index]
            for index in range(source_shot_texture_root + 1, source_shot_start)
        }
        for index in range(
            target_razorbat_texture_root + 1, target_razorbat_start
        ):
            opcode, target_capacity, target_offset = rebuilt_instructions[index]
            operation = opcode & 0xFF
            if operation not in source_shot_texture_records:
                continue
            source_record = source_shot_texture_records[operation]
            if source_record.argument > target_capacity:
                raise FormatError(
                    f"Mysterio shot texture operation 0x{operation:02X} does not fit"
                )
            rebuilt_instructions[index] = (
                opcode, source_record.argument, target_offset
            )
            shot_copy_specs.append((
                f"Mysterio shot texture operation 0x{operation:02X}",
                source_record.value, source_record.argument,
                target_offset, target_capacity,
            ))

    # Prototype 4 experiment: dictionary family 0x0180 constructs the actor
    # skeleton. Its operation-3 array is 0x114 bytes for Mysterio (68 names
    # plus a count/header word) and 0xE8 for Goblin2 (57 plus one). Append the
    # complete source family block to segment 1 and redirect the existing
    # Goblin2 family records without changing the playable controller records.
    rig_block = b""
    rig_relative_offset = 0
    if include_full_rig or include_hybrid_rig:
        source_rig_op3 = next(
            item for item in source_instructions
            if item.family == 0x0180 and item.operation == 0x03
            and item.argument == 0x114
        )
        target_rig_op3_index = next(
            index for index, (opcode, argument, _value) in enumerate(rebuilt_instructions)
            if ((opcode >> 8) & 0xFFFF) == 0x0180
            and (opcode & 0xFF) == 0x03 and argument == 0xE8
        )
        source_rig_indices = [
            item.index for item in source_instructions
            if item.family == 0x0180
            and source_rig_op3.index - 2 <= item.index <= source_rig_op3.index + 8
        ]
        target_rig_indices = [
            index for index, (opcode, _argument, _value) in enumerate(rebuilt_instructions)
            if ((opcode >> 8) & 0xFFFF) == 0x0180
            and target_rig_op3_index - 2 <= index <= target_rig_op3_index + 8
        ]
        if len(source_rig_indices) != 11 or len(target_rig_indices) != 11:
            raise FormatError("expected eleven 0x0180 skeleton records")
        source_rig_records = [source_instructions[index] for index in source_rig_indices]
        target_rig_records = [rebuilt_instructions[index] for index in target_rig_indices]
        source_segment1 = source_header.segments[1]
        target_segment1 = target_header.segments[1]
        if include_full_rig:
            source_rig_start = min(item.value for item in source_rig_records)
            source_rig_end = max(item.value + item.argument for item in source_rig_records)
            rig_block = source[
                source_segment1.offset + source_rig_start:
                source_segment1.offset + source_rig_end
            ]
            rig_parts = [
                source[
                    source_segment1.offset + item.value:
                    source_segment1.offset + item.value + item.argument
                ] for item in source_rig_records
            ]
        else:
            source_parts = {
                item.operation: source[
                    source_segment1.offset + item.value:
                    source_segment1.offset + item.value + item.argument
                ] for item in source_rig_records
            }
            target_parts = {
                opcode & 0xFF: target[
                    target_segment1.offset + value:
                    target_segment1.offset + value + argument
                ] for opcode, argument, value in target_rig_records
            }
            source_hashes = list(struct.unpack(
                f"<{(len(source_parts[0x03]) - 4) // 4}I", source_parts[0x03][4:]
            ))
            target_hashes = list(struct.unpack(
                f"<{(len(target_parts[0x03]) - 4) // 4}I", target_parts[0x03][4:]
            ))
            source_only = [value for value in source_hashes if value not in set(target_hashes)]
            target_only = [value for value in target_hashes if value not in set(source_hashes)]
            if len(source_only) != 15 or len(target_only) != 4:
                raise FormatError(
                    f"expected 15 source-only and 4 target-only bones, found "
                    f"{len(source_only)} and {len(target_only)}"
                )
            reused = [
                value for value in source_only
                if names[value].lower() == "bip01 spine3"
                or names[value].lower().endswith("nub")
            ]
            if len(reused) != 4:
                raise FormatError(f"expected spine3 plus three cape nubs, found {len(reused)}")
            appended = [value for value in source_only if value not in set(reused)]
            hybrid_hashes = list(target_hashes)
            reused_slots: dict[int, int] = {}
            for old_hash, new_hash in zip(target_only, reused):
                slot = hybrid_hashes.index(old_hash)
                hybrid_hashes[slot] = new_hash
                reused_slots[slot] = new_hash
            hybrid_hashes.extend(appended)
            if len(hybrid_hashes) != 68:
                raise FormatError(f"hybrid rig must contain 68 bones, found {len(hybrid_hashes)}")
            source_index = {value: index for index, value in enumerate(source_hashes)}
            hybrid_index = {value: index for index, value in enumerate(hybrid_hashes)}
            source_parents = list(struct.unpack(
                f"<{len(source_parts[0x09]) // 4}i", source_parts[0x09]
            ))[1:]

            def extend_records(operation: int, width: int, header_count: int = 1,
                               remap_indices: bool = False) -> bytes:
                source_data = source_parts[operation]
                target_data = target_parts[operation]
                result = bytearray(target_data)
                for slot, bone_hash in reused_slots.items():
                    index = source_index[bone_hash]
                    chunk = bytearray(source_data[
                        (index + header_count) * width:
                        (index + header_count + 1) * width
                    ])
                    if remap_indices:
                        value = struct.unpack_from("<i", chunk)[0]
                        if value > 0:
                            struct.pack_into(
                                "<i", chunk, 0,
                                hybrid_index[source_hashes[value - 1]] + 1,
                            )
                    start = (slot + header_count) * width
                    result[start:start + width] = chunk
                for bone_hash in appended:
                    index = source_index[bone_hash]
                    chunk = bytearray(source_data[
                        (index + header_count) * width:
                        (index + header_count + 1) * width
                    ])
                    if remap_indices:
                        value = struct.unpack_from("<i", chunk)[0]
                        if value > 0:
                            struct.pack_into(
                                "<i", chunk, 0,
                                hybrid_index[source_hashes[value - 1]] + 1,
                            )
                    result.extend(chunk)
                return bytes(result)

            part01 = bytearray(target_parts[0x01])
            hybrid_count = len(hybrid_hashes)
            part03 = target_parts[0x03][:4] + struct.pack(f"<{hybrid_count}I", *hybrid_hashes)
            struct.pack_into("<I", part01, 8, hybrid_count + 1)
            struct.pack_into("<I", part01, 16, len(target_parts[0x02]) + len(part03))
            parent_values = list(struct.unpack(
                f"<{len(target_parts[0x09]) // 4}i", target_parts[0x09]
            ))
            for slot, bone_hash in reused_slots.items():
                parent = source_parents[source_index[bone_hash]]
                parent_values[slot + 1] = (
                    0 if parent <= 0 else hybrid_index[source_hashes[parent - 1]] + 1
                )
            for bone_hash in appended:
                parent = source_parents[source_index[bone_hash]]
                parent_values.append(
                    0 if parent <= 0 else hybrid_index[source_hashes[parent - 1]] + 1
                )
            part09 = struct.pack(f"<{len(parent_values)}i", *parent_values)
            identity = struct.pack(f"<{hybrid_count + 1}I", *range(hybrid_count + 1))
            children: list[list[int]] = [[] for _ in range(hybrid_count)]
            roots: list[int] = []
            for bone_index, parent_reference in enumerate(parent_values[1:]):
                if parent_reference == 0:
                    roots.append(bone_index)
                else:
                    children[parent_reference - 1].append(bone_index)
            traversal_indices: list[int] = []

            def visit(bone_index: int) -> None:
                traversal_indices.append(bone_index)
                for child_index in children[bone_index]:
                    visit(child_index)

            for root_index in roots:
                visit(root_index)
            if len(traversal_indices) != hybrid_count or len(set(traversal_indices)) != hybrid_count:
                raise FormatError("hybrid hierarchy is cyclic or disconnected")
            traversal = struct.pack(
                f"<{hybrid_count}I", *(index + 1 for index in traversal_indices)
            )
            inverse = [0] * hybrid_count
            for position, bone_index in enumerate(traversal_indices):
                inverse[bone_index] = position + 1
            child_counts = struct.pack(
                f"<{hybrid_count + 1}I",
                len(roots), *(len(items) for items in children),
            )
            traversal_inverse = struct.pack(
                f"<{hybrid_count + 1}I", 0, *inverse
            )
            hybrid_parts = {
                0x01: bytes(part01), 0x02: target_parts[0x02], 0x03: part03,
                0x09: part09, 0x04: child_counts,
                0x05: identity, 0x06: identity, 0x07: traversal,
                0x08: traversal_inverse,
                0x10: extend_records(0x10, 12), 0x11: extend_records(0x11, 1),
            }
            rig_parts = [hybrid_parts[item.operation] for item in source_rig_records]
            rig_block = b"".join(rig_parts)
        rig_relative_offset = (target_header.segments[1].size + 0xF) & ~0xF
        cursor = 0
        for target_index, source_item, part in zip(
            target_rig_indices, source_rig_records, rig_parts
        ):
            rebuilt_instructions[target_index] = (
                source_item.opcode,
                len(part),
                rig_relative_offset + cursor,
            )
            cursor += len(part)

    # Replace Goblin2's primary texture wrapper in place. Mysterio's bundle is
    # only 0x1160 bytes larger, so shifting segment-0 resources by that small
    # delta avoids retaining an unused 0x35E80-byte Goblin2 texture bundle.
    source_texture_root = max(
        index for index in range(source_group_start)
        if source_instructions[index].opcode == 0x8401B600
    )
    target_texture_root = max(
        index for index in range(target_group_start)
        if target_instructions[index].opcode == 0x8401B600
    )
    source_texture_records = {
        source_instructions[index].operation: source_instructions[index]
        for index in range(source_texture_root + 1, source_group_start)
    }
    texture_bundle_offset = 0
    for index in range(target_texture_root + 1, target_group_start):
        opcode, argument, value = rebuilt_instructions[index]
        operation = opcode & 0xFF
        if operation == 0x01:
            rebuilt_instructions[index] = (
                opcode,
                source_texture_records[operation].argument,
                source_texture_records[operation].value,
            )
        elif operation == 0x03:
            source_record = source_texture_records[operation]
            rebuilt_instructions[index] = (
                opcode,
                source_record.argument,
                source_record.value,
            )

    source_helmet_start = next(
        item.index for item in source_instructions
        if item.opcode == 0x8201B000
        and source_instructions[item.index + 1].value
        == source_helmet_group.metadata_offset
    )
    source_helmet_texture_root = max(
        index for index in range(source_helmet_start)
        if source_instructions[index].opcode == 0x8401B600
    )
    source_helmet_texture_records = {
        source_instructions[index].operation: source_instructions[index]
        for index in range(source_helmet_texture_root + 1, source_helmet_start)
    }
    target_secondary_texture_root_original = next(
        index for index in range(remove_end, len(target_instructions))
        if target_instructions[index].opcode == 0x8401B600
    )
    target_secondary_texture_root = target_secondary_texture_root_original + delta
    source_helmet_descriptor = source_helmet_texture_records[0x01]
    source_helmet_pixels = source_helmet_texture_records[0x03]
    helmet_texture_span_start = source_helmet_descriptor.value
    helmet_texture_span_end = (
        source_helmet_pixels.value + source_helmet_pixels.argument
    )
    helmet_texture_bundle = source[
        helmet_texture_span_start:helmet_texture_span_end
    ]
    helmet_texture_bundle_offset = (
        texture_bundle_offset + source_group.metadata_offset
    )
    if INCLUDE_EXPERIMENTAL_HELMET_MERGE:
        for index in range(
            target_secondary_texture_root + 1, target_secondary_texture_root + 3
        ):
            opcode, argument, value = rebuilt_instructions[index]
            operation = opcode & 0xFF
            source_record = source_helmet_texture_records[operation]
            rebuilt_instructions[index] = (
                opcode,
                source_record.argument,
                helmet_texture_bundle_offset
                + (source_record.value - helmet_texture_span_start),
            )

    spine2_hash = next(
        value for value, name in names.items() if name.lower() == "bip01 spine2"
    )
    spine3_hash = next(
        value for value, name in names.items() if name.lower() == "bip01 spine3"
    )

    output = bytearray(target)
    changed_ranges = []
    for label, source_offset, source_size, target_offset, target_size in (
        ("materials", source_group.metadata_offset, source_group.metadata_size,
         target_group.metadata_offset, target_group.metadata_size),
        ("indices", source_group.index_offset, source_group.index_size,
         target_group.index_offset, target_group.index_size),
        ("vertices", source_group.vertex_offset, source_group.vertex_size,
         target_group.vertex_offset, target_group.vertex_size),
        ("stream table", source_group.pointer_offset, source_group.pointer_size,
         target_group.pointer_offset, target_group.pointer_size),
        ("mesh headers", source_group.header_offset, source_group.header_size,
         target_group.header_offset, target_group.header_size),
    ):
        changed_ranges.append(copy_block(
            output, source, source_offset, source_size, target_offset, target_size, label
        ))

    for label, source_offset, source_size, target_offset, target_size in shot_copy_specs:
        changed_ranges.append(copy_block(
            output, source, source_offset, source_size,
            target_offset, target_size, label,
        ))

    # Merge Mysterio's standalone glass dome as the eighth, always-present
    # primary mesh. It retains its native unskinned vertex streams and authored
    # head-space coordinates for this first attachment pass.
    if INCLUDE_EXPERIMENTAL_HELMET_MERGE:
        append_specs = (
            (source_helmet_group.metadata_offset, source_helmet_group.metadata_size,
             target_group.metadata_offset + source_group.metadata_size),
            (source_helmet_group.index_offset, source_helmet_group.index_size,
             target_group.index_offset + source_group.index_size),
            (source_helmet_group.vertex_offset, source_helmet_group.vertex_size,
             target_group.vertex_offset + source_group.vertex_size),
        )
        for source_offset, size, target_offset in append_specs:
            output[target_offset:target_offset + size] = source[source_offset:source_offset + size]

        helmet_pointer_data = bytearray(
            source[
                source_helmet_group.pointer_offset:
                source_helmet_group.pointer_offset + source_helmet_group.pointer_size
            ]
        )
        for offset in range(0, len(helmet_pointer_data), 8):
            relative = struct.unpack_from("<I", helmet_pointer_data, offset)[0]
            struct.pack_into(
                "<I", helmet_pointer_data, offset, relative + source_group.vertex_size
            )
        helmet_pointer_target = target_group.pointer_offset + source_group.pointer_size
        output[
            helmet_pointer_target:helmet_pointer_target + len(helmet_pointer_data)
        ] = helmet_pointer_data

        helmet_header = bytearray(
            source[
                source_helmet_group.header_offset:
                source_helmet_group.header_offset + source_helmet_group.header_size
            ]
        )
        struct.pack_into(
            "<I", helmet_header, 0x00,
            struct.unpack_from("<I", helmet_header, 0x00)[0] + source_group.index_size,
        )
        struct.pack_into("<I", helmet_header, 0x0C, source_group.pointer_size)
        struct.pack_into("<I", helmet_header, 0x20, source_group.metadata_size)
        helmet_header_target = target_group.header_offset + source_group.header_size
        output[
            helmet_header_target:helmet_header_target + len(helmet_header)
        ] = helmet_header

    used_indices: set[int] = set()
    scanned_vertices = 0
    for mesh_offset in range(
        source_group.header_offset,
        source_group.header_offset + source_group.header_size,
        0x38,
    ):
        fields = struct.unpack_from("<14I", source, mesh_offset)
        vertex_count = fields[2] & 0xFFFF
        streams = stream_records(source, source_group, mesh_offset)
        if 0x000704D4 not in streams or 0x000510B0 not in streams:
            raise FormatError("skinned mesh is missing bone indices or weights")
        bone_relative = streams[0x000704D4]
        weight_relative = streams[0x000510B0]
        for vertex in range(vertex_count):
            source_bones = source_group.vertex_offset + bone_relative + vertex * 4
            source_weights = source_group.vertex_offset + weight_relative + vertex * 16
            indices = source[source_bones:source_bones + 4]
            weights = struct.unpack_from("<4f", source, source_weights)
            if abs(sum(weights) - 1.0) > 1e-4:
                raise FormatError("vertex weights do not sum to one")
            used_indices.update(
                bone_index for bone_index, weight in zip(indices, weights)
                if weight > 1e-6
            )
            scanned_vertices += 1

    source_records = {
        source_instructions[index].operation: source_instructions[index]
        for index in range(source_group_start + 1, source_group_start + 8)
    }
    target_records = {
        target_instructions[index].operation: target_instructions[index]
        for index in range(target_group_start + 1, target_group_start + 8)
    }
    for operation, label in ((0x02, "mesh grouping table"), (0x03, "mesh group count")):
        source_record = source_records[operation]
        target_record = target_records[operation]
        changed_ranges.append(copy_block(
            output,
            source,
            source_record.value,
            source_record.argument,
            target_record.value,
            target_record.argument,
            label,
        ))
    if INCLUDE_EXPERIMENTAL_HELMET_MERGE:
        struct.pack_into(
            "<I", output, target_records[0x03].value + 4,
            source_group.header_size // 0x38 + 1,
        )

    # Verify the in-place model changes before expanding/reassembling segments.
    for index, (before, after) in enumerate(zip(target, output)):
        if before == after:
            continue
        if not any(start <= index < end for start, end in changed_ranges):
            raise FormatError(f"unexpected change outside model buffers at 0x{index:X}")

    # B008 describes the primary model's complete segment-3 companion payload.
    # It contains skinning/bind metadata and must match the transplanted model.
    # Segment 3 is the final non-empty segment, so it can be safely expanded.
    source_segment3 = source_header.segments[3]
    target_segment3 = target_header.segments[3]
    companion = bytearray(source[source_segment3.offset:source_segment3.end])
    spine3_pattern = struct.pack("<I", spine3_hash)
    spine2_pattern = struct.pack("<I", spine2_hash)
    spine3_replacements = 0
    if not (include_full_rig or include_hybrid_rig):
        cursor = 0
        while True:
            cursor = companion.find(spine3_pattern, cursor)
            if cursor < 0:
                break
            companion[cursor:cursor + 4] = spine2_pattern
            spine3_replacements += 1
            cursor += 4
    cape_replacements: dict[str, int] = {}
    cape_targets = ({
        "capeleft": "bip01 l clavicle",
        "capemid": "bip01 spine2",
        "caperight": "bip01 r clavicle",
    } if INCLUDE_EXPERIMENTAL_CAPE_COLLAPSE else {})
    name_to_hash = {name.lower(): value for value, name in names.items()}
    for source_name, target_name in cape_targets.items():
        target_hash = name_to_hash[target_name]
        count = 0
        for bone_hash, bone_name in names.items():
            if not bone_name.lower().startswith(f"bip01 {source_name}"):
                continue
            pattern = struct.pack("<I", bone_hash)
            replacement = struct.pack("<I", target_hash)
            cursor = 0
            while True:
                cursor = companion.find(pattern, cursor)
                if cursor < 0:
                    break
                companion[cursor:cursor + 4] = replacement
                count += 1
                cursor += 4
        cape_replacements[source_name] = count
    texture_bundle = source[:source_group.metadata_offset]
    if len(texture_bundle) != sum(
        source_texture_records[operation].argument for operation in (0x01, 0x03)
    ):
        raise FormatError("primary texture wrapper does not cover the pre-model bundle")
    texture_insert_delta = len(texture_bundle) - target_group.metadata_offset
    if texture_insert_delta < 0:
        raise FormatError("Mysterio primary texture bundle unexpectedly shrank")
    segment0 = (
        texture_bundle
        + output[target_group.metadata_offset:target_header.segments[0].end]
        + (helmet_texture_bundle if INCLUDE_EXPERIMENTAL_HELMET_MERGE else b"")
    )
    # Segment-0 data records use high bytes 0x02 and 0x04. Everything at or
    # after the old primary-model boundary moved by the insertion delta; the
    # primary texture records themselves remain at offsets 0 and 0xC0.
    for index, (opcode, argument, value) in enumerate(rebuilt_instructions):
        if (opcode >> 24) in (0x02, 0x04) and value >= target_group.metadata_offset:
            rebuilt_instructions[index] = (
                opcode, argument, value + texture_insert_delta
            )
    segment1 = output[
        target_header.segments[1].offset:target_header.segments[1].end
    ]
    if include_full_rig or include_hybrid_rig:
        segment1 += b"\0" * (rig_relative_offset - len(segment1)) + rig_block
    output = bytearray(segment0 + segment1 + companion)

    BUILT.parent.mkdir(parents=True, exist_ok=True)
    BUILT.write_bytes(output)
    target_dict_bytes = bytearray(target_dict_input.read_bytes())
    struct.pack_into("<I", target_dict_bytes, 0x0C, len(output))
    struct.pack_into("<I", target_dict_bytes, 0x10, len(segment0))
    struct.pack_into("<I", target_dict_bytes, 0x10 + 1 * 8, len(segment1))
    struct.pack_into("<I", target_dict_bytes, 0x10 + 3 * 8, len(companion))
    BUILT_DICT.write_bytes(
        target_dict_bytes[:0x50]
        + b"".join(struct.pack("<3I", *item) for item in rebuilt_instructions)
    )
    # Round-trip the rebuilt dictionary and require the intended model sizes.
    _, rebuilt_group_header, rebuilt_group_instructions, *_ = load_archive(
        BUILT, BUILT_DICT, HASHID
    )
    rebuilt_group = find_mesh_groups(rebuilt_group_instructions)[0]
    if rebuilt_group.header_size != combined_sizes[0x04]:
        raise FormatError("rebuilt dictionary did not adopt the merged mesh count")
    return {
        "output": str(BUILT),
        "sha256": digest(BUILT),
        "dict_output": str(BUILT_DICT),
        "dict_sha256": digest(BUILT_DICT),
        "dict_instruction_delta": delta,
        "source_meshes": source_group.header_size // 0x38,
        "merged_meshes": combined_sizes[0x04] // 0x38,
        "target_slots": target_group.header_size // 0x38,
        "scanned_vertices": scanned_vertices,
        "active_source_bones": sorted(used_indices),
        "companion_size": len(companion),
        "primary_texture_bundle_size": len(texture_bundle),
        "primary_texture_bundle_offset": texture_bundle_offset,
        "primary_texture_compaction_delta": texture_insert_delta,
        "helmet_merge_enabled": INCLUDE_EXPERIMENTAL_HELMET_MERGE,
        "cape_collapse_enabled": INCLUDE_EXPERIMENTAL_CAPE_COLLAPSE,
        "full_mysterio_rig_enabled": include_full_rig,
        "hybrid_mysterio_rig_enabled": include_hybrid_rig,
        "full_rig_block_size": len(rig_block),
        "full_rig_segment1_offset": rig_relative_offset if include_full_rig else 0,
        "helmet_texture_bundle_size": (
            len(helmet_texture_bundle) if INCLUDE_EXPERIMENTAL_HELMET_MERGE else 0
        ),
        "spine3_hash_replacements": spine3_replacements,
        "cape_hash_replacements": cape_replacements,
        "mysterio_shot_enabled": include_mysterio_shot,
        "mysterio_shot_carrier": (
            "Goblin2 Razor Bat" if include_mysterio_shot else "disabled"
        ),
        "spine3_fallback": (
            "native bip01 spine3 retained" if (include_full_rig or include_hybrid_rig)
            else "bip01 spine2 in model companion metadata"
        ),
    }


def install(include_mysterio_shot: bool = False) -> None:
    if not BUILT.is_file():
        build()
    BACKUP.parent.mkdir(parents=True, exist_ok=True)
    if not BACKUP.exists():
        if digest(TARGET) != EXPECTED[TARGET]:
            raise SystemExit("Refusing to back up an already modified goblin2.data")
        shutil.copy2(TARGET, BACKUP)
    if not BACKUP_DICT.exists():
        if digest(TARGET_DICT) != EXPECTED[TARGET_DICT]:
            raise SystemExit("Refusing to back up an already modified goblin2.dict")
        shutil.copy2(TARGET_DICT, BACKUP_DICT)
    if digest(BACKUP) != EXPECTED[TARGET]:
        raise SystemExit("Stored goblin2.data backup does not match retail")
    if digest(BACKUP_DICT) != EXPECTED[TARGET_DICT]:
        raise SystemExit("Stored goblin2.dict backup does not match retail")
    shutil.copy2(BUILT, TARGET)
    shutil.copy2(BUILT_DICT, TARGET_DICT)
    set_razorbat_presentation(include_mysterio_shot)
    print(f"Installed Prototype 3 data: {digest(TARGET)}")
    print(f"Installed Prototype 3 dict: {digest(TARGET_DICT)}")
    if include_mysterio_shot:
        print("Installed Mysterio boss-shot presentation for Goblin2 Razor Bat")


def restore() -> None:
    if (
        not BACKUP.is_file() or digest(BACKUP) != EXPECTED[TARGET]
        or not BACKUP_DICT.is_file() or digest(BACKUP_DICT) != EXPECTED[TARGET_DICT]
    ):
        raise SystemExit("Verified retail Goblin2 data/dict backups are not available")
    shutil.copy2(BACKUP, TARGET)
    shutil.copy2(BACKUP_DICT, TARGET_DICT)
    set_razorbat_presentation(False)
    print(f"Restored retail goblin2.data: {digest(TARGET)}")
    print(f"Restored retail goblin2.dict: {digest(TARGET_DICT)}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build the Mysterio-on-Goblin2 model prototype")
    parser.add_argument("--install", action="store_true")
    parser.add_argument("--restore", action="store_true")
    parser.add_argument(
        "--full-rig", action="store_true",
        help="experimental Prototype 4: instantiate Mysterio's complete 68-bone rig",
    )
    parser.add_argument(
        "--hybrid-rig", action="store_true",
        help="experimental Prototype 5: keep Goblin2 indices and append Mysterio-only bones",
    )
    parser.add_argument(
        "--mysterio-shot", action="store_true",
        help="replace Razor Bat presentation with Mysterio's boss shot geometry",
    )
    args = parser.parse_args()
    if args.install and args.restore:
        parser.error("choose either --install or --restore")
    if args.restore:
        restore()
        return
    result = build(
        include_full_rig=args.full_rig,
        include_hybrid_rig=args.hybrid_rig,
        include_mysterio_shot=args.mysterio_shot,
    )
    for key, value in result.items():
        print(f"{key}: {value}")
    if args.install:
        install(include_mysterio_shot=args.mysterio_shot)


if __name__ == "__main__":
    main()
