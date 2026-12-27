from __future__ import annotations

import dataclasses
import json
import math
from pathlib import Path
import struct
from typing import Iterable

DICT_MAGIC = 0xA9F32458
HEADER_SIZE = 0x50


class FormatError(ValueError):
    pass


@dataclasses.dataclass(frozen=True)
class Segment:
    offset: int
    size: int


@dataclasses.dataclass(frozen=True)
class Instruction:
    index: int
    opcode: int
    size: int
    offset: int

    @property
    def family(self) -> int:
        return (self.opcode >> 8) & 0xFFFF

    @property
    def operation(self) -> int:
        return self.opcode & 0xFF

    @property
    def segment(self) -> int:
        # Allocation opcodes 0x02/0x12 refer to segments zero/one.
        return (self.opcode >> 28) & 0x7


def read_dict(path: Path) -> tuple[list[Segment], list[Instruction]]:
    raw = path.read_bytes()
    if len(raw) < HEADER_SIZE or struct.unpack_from("<I", raw)[0] != DICT_MAGIC:
        raise FormatError(f"Not a supported Friend or Foe dictionary: {path.name}")
    segments: list[Segment] = []
    cursor = 0
    for index in range(8):
        size = struct.unpack_from("<I", raw, 0x10 + index * 8)[0]
        segments.append(Segment(cursor, size))
        cursor += size
    instructions = [
        Instruction(i, *struct.unpack_from("<III", raw, offset))
        for i, offset in enumerate(range(HEADER_SIZE, len(raw), 12))
    ]
    return segments, instructions


def absolute(item: Instruction, segments: list[Segment]) -> int:
    return segments[item.segment].offset + item.offset


def read_hashes(path: Path) -> dict[int, str]:
    raw = path.read_bytes()
    count = struct.unpack_from("<I", raw)[0]
    strings = 4 + count * 8
    result: dict[int, str] = {}
    for index in range(count):
        value, relative = struct.unpack_from("<II", raw, 4 + index * 8)
        start = strings + relative
        end = raw.find(b"\0", start)
        result[value] = raw[start:end].decode("utf-8", "replace")
    return result


def _rig_records(instructions: list[Instruction]) -> list[Instruction]:
    candidates: list[list[Instruction]] = []
    for item in instructions:
        if item.family != 0x0180 or item.operation != 0x03 or item.size < 8:
            continue
        window = [
            other for other in instructions[max(0, item.index - 2):item.index + 9]
            if other.family == 0x0180
        ]
        if {x.operation for x in window} >= {1, 2, 3, 4, 5, 6, 7, 8, 9, 0x10, 0x11}:
            candidates.append(window)
    if not candidates:
        raise FormatError("No character skeleton was found")
    return max(candidates, key=lambda group: next(x.size for x in group if x.operation == 3))


def read_skeleton(data: bytes, segments: list[Segment], instructions: list[Instruction], names: dict[int, str]) -> dict:
    records = {item.operation: item for item in _rig_records(instructions)}
    def part(operation: int) -> bytes:
        item = records[operation]
        start = absolute(item, segments)
        return data[start:start + item.size]

    hashes = list(struct.unpack(f"<{(len(part(3)) - 4) // 4}I", part(3)[4:]))
    parents_raw = list(struct.unpack(f"<{len(part(9)) // 4}i", part(9)))[1:]
    positions_raw = list(struct.iter_unpack("<3f", part(0x10)[12:]))
    animated_raw = part(0x11)[1:]
    count = min(len(hashes), len(parents_raw), len(positions_raw))
    traversal_raw = struct.unpack(f"<{len(part(7)) // 4}I", part(7))
    animation_order = [value - 1 for value in traversal_raw if 1 <= value <= count]
    bones = []
    for index in range(count):
        parent = parents_raw[index] - 1 if parents_raw[index] > 0 else -1
        position = list(positions_raw[index])
        if not all(math.isfinite(value) and abs(value) < 10000 for value in position):
            position = [0.0, 0.0, 0.0]
        bones.append({
            "name": names.get(hashes[index], f"bone_{index:03d}"),
            "hash": hashes[index],
            "parent": parent,
            "position": position,
            "animated": bool(animated_raw[index]) if index < len(animated_raw) else True,
        })
    return {"bones": bones, "hashes": hashes[:count], "animationOrder": animation_order}


def _mesh_groups(instructions: list[Instruction]) -> list[dict[int, Instruction]]:
    groups = []
    for item in instructions:
        if item.opcode != 0x8201B000:
            continue
        records = {0: item}
        for candidate in instructions[item.index + 1:item.index + 12]:
            if candidate.family != 0x01B0:
                break
            records[candidate.operation] = candidate
        if {4, 5, 6, 7, 0x16} <= records.keys():
            groups.append(records)
    return groups


def _palette(data: bytes, segment: Segment, skeleton_hashes: list[int]) -> list[int]:
    wanted = {value: index for index, value in enumerate(skeleton_hashes)}
    best_score = -1
    best: list[int] = []
    end = segment.offset + segment.size
    for offset in range(segment.offset, max(segment.offset, end - 256) + 1, 4):
        values = struct.unpack_from("<64I", data, offset)
        score = sum(value in wanted for value in values)
        if score > best_score:
            best_score = score
            best = [wanted.get(value, 0) for value in values]
    return best if best_score >= 4 else list(range(64))


def read_model(data: bytes, segments: list[Segment], instructions: list[Instruction], names: dict[int, str], skeleton: dict) -> dict:
    groups = _mesh_groups(instructions)
    if not groups:
        raise FormatError("No renderable model buffers were found")
    records = groups[0]
    skeleton_index = {value: index for index, value in enumerate(skeleton["hashes"])}
    next_group = next(
        (item.index for item in instructions[records[0].index + 1:] if item.opcode == 0x8201B000),
        len(instructions),
    )
    companion = instructions[records[0].index:next_group]
    palette_records = [item for item in companion if item.opcode == 0x3201B00B]
    palettes: list[list[int]] = []
    for item in palette_records:
        start = absolute(item, segments)
        hashes = struct.unpack_from(f"<{item.size // 4}I", data, start)
        palettes.append([skeleton_index.get(value, 0) for value in hashes])
    bind_item = next((item for item in companion if item.opcode == 0x3201B00A), None)
    bind_by_hash: dict[int, list[float]] = {}
    if bind_item and bind_item.size % 68 == 0:
        start = absolute(bind_item, segments)
        for offset in range(0, bind_item.size, 68):
            bone_hash = struct.unpack_from("<I", data, start + offset)[0]
            bind_by_hash[bone_hash] = list(
                struct.unpack_from("<16f", data, start + offset + 4)
            )
    header = records[4]
    pointers = records[5]
    vertices = records[6]
    indices = records[7]
    meshes = []
    header_start = absolute(header, segments)
    pointer_start = absolute(pointers, segments)
    vertex_start = absolute(vertices, segments)
    index_start = absolute(indices, segments)
    mesh_count = header.size // 0x38
    headers = [struct.unpack_from("<14I", data, header_start + i * 0x38) for i in range(mesh_count)]
    for mesh_index, fields in enumerate(headers):
        index_relative, index_count, packed, pointer_relative = fields[:4]
        vertex_count = packed & 0xFFFF
        this_pointer = pointer_start + pointer_relative
        next_pointer = pointer_start + (headers[mesh_index + 1][3] if mesh_index + 1 < mesh_count else pointers.size)
        streams = {
            stream_format: stream_offset
            for stream_offset, stream_format in struct.iter_unpack("<II", data[this_pointer:next_pointer])
        }
        if 0x00010C67 not in streams:
            continue
        pos = vertex_start + streams[0x00010C67]
        positions = [value for row in struct.iter_unpack("<3f", data[pos:pos + vertex_count * 12]) for value in row]
        raw_indices = struct.unpack_from(f"<{index_count}H", data, index_start + index_relative)
        triangles = []
        for tri in range(2, len(raw_indices)):
            a, b, c = raw_indices[tri - 2:tri + 1]
            if tri & 1:
                a, b = b, a
            if a == b or b == c or a == c or max(a, b, c) >= vertex_count:
                continue
            # Strip connectors sometimes use distinct vertices at the same
            # bind-pose position.  They are degenerate before skinning but
            # become enormous triangles once those copies follow different
            # bones, so reject them by geometric area as well as by index.
            ax, ay, az = positions[a * 3:a * 3 + 3]
            bx, by, bz = positions[b * 3:b * 3 + 3]
            cx, cy, cz = positions[c * 3:c * 3 + 3]
            ux, uy, uz = bx - ax, by - ay, bz - az
            vx, vy, vz = cx - ax, cy - ay, cz - az
            cross_x = uy * vz - uz * vy
            cross_y = uz * vx - ux * vz
            cross_z = ux * vy - uy * vx
            if cross_x * cross_x + cross_y * cross_y + cross_z * cross_z > 1e-16:
                triangles.extend((a, b, c))
        palette = palettes[mesh_index] if mesh_index < len(palettes) else list(range(64))
        skin_indices: list[int] = []
        skin_weights: list[float] = []
        if 0x000704D4 in streams and 0x000510B0 in streams:
            bi = vertex_start + streams[0x000704D4]
            bw = vertex_start + streams[0x000510B0]
            for vertex in range(vertex_count):
                local = data[bi + vertex * 4:bi + vertex * 4 + 4]
                skin_indices.extend(palette[value] if value < len(palette) else 0 for value in local)
                weights = struct.unpack_from("<4f", data, bw + vertex * 16)
                total = sum(max(0.0, value) for value in weights) or 1.0
                skin_weights.extend(max(0.0, value) / total for value in weights)
        meshes.append({
            "name": names.get(fields[5], f"mesh_{mesh_index:02d}"),
            "material": names.get(fields[4], f"material_{fields[4]:08X}"),
            "positions": positions,
            "indices": triangles,
            "skinIndices": skin_indices,
            "skinWeights": skin_weights,
        })
    return {
        "meshes": meshes,
        "bones": skeleton["bones"],
        "animationOrder": skeleton["animationOrder"],
        "bindMatrices": [
            bind_by_hash.get(bone_hash) for bone_hash in skeleton["hashes"]
        ],
    }


def list_clips(data_path: Path, names: dict[int, str]) -> list[dict]:
    dict_path = data_path.with_suffix(".dict")
    if not dict_path.exists():
        return []
    data = data_path.read_bytes()
    segments, instructions = read_dict(dict_path)
    clips = []
    roots = [item for item in instructions if item.family == 0x0170 and item.operation == 1 and item.size >= 0x50]
    for root in roots:
        start = absolute(root, segments)
        if start + 16 > len(data):
            continue
        name_hash, frames, bones = struct.unpack_from("<III", data, start + 4)
        if not (1 <= frames <= 2000 and 1 <= bones <= 256):
            continue
        clips.append({
            "id": f"{data_path.name}:{root.index}",
            "name": names.get(name_hash, f"animation_{name_hash:08X}"),
            "frames": frames,
            "bones": bones,
            "source": str(data_path),
            "instruction": root.index,
        })
    return clips


def _normalize(values: Iterable[float]) -> list[float]:
    result = list(values)
    length = math.sqrt(sum(value * value for value in result)) or 1.0
    return [value / length for value in result]


def _decode_track(raw: bytes, flags: int, frames: int) -> list[list[float]]:
    samples: list[list[float]] = []
    if flags & 1:
        # The game's compact rotation path stores a cyclic 16-bit angle.  Its
        # native converter (Game.exe 0x43196E) halves that angle and emits a
        # quaternion around local Z: (0, 0, sin(a/2), cos(a/2)).
        axis = 2
        values = struct.unpack(f"<{len(raw) // 2}H", raw[:len(raw) // 2 * 2])
        for value in values:
            angle = value * math.tau / 65536.0
            quaternion = [0.0, 0.0, 0.0, math.cos(angle * 0.5)]
            quaternion[axis] = math.sin(angle * 0.5)
            samples.append(quaternion)
    elif flags & 0x10:
        for offset in range(0, len(raw) - 7, 8):
            samples.append(_normalize(value / 32768.0 for value in struct.unpack_from("<4h", raw, offset)))
    elif flags & 0x20:
        # Four signed 12-bit values are packed into six bytes.  This mirrors
        # Game.exe's decoder at 0x43D479.
        for offset in range(0, len(raw) - 5, 6):
            b0, b1, b2, b3, b4, b5 = raw[offset:offset + 6]
            packed = (
                (b0 << 8) | (b1 & 0xF0),
                (b2 << 8) | ((b1 & 0x0F) << 4),
                (b3 << 8) | (b4 & 0xF0),
                (b5 << 8) | ((b4 & 0x0F) << 4),
            )
            signed = [value - 0x10000 if value & 0x8000 else value for value in packed]
            samples.append(_normalize(value / 32768.0 for value in signed))
    else:
        for offset in range(0, len(raw) - 3, 4):
            samples.append(_normalize(value / 128.0 for value in struct.unpack_from("<4b", raw, offset)))
    if not samples:
        return [[0.0, 0.0, 0.0, 1.0]] * frames
    if len(samples) == frames:
        return samples
    if len(samples) == 1:
        return samples * frames
    output = []
    for frame in range(frames):
        position = frame * (len(samples) - 1) / max(1, frames - 1)
        left = int(position)
        right = min(left + 1, len(samples) - 1)
        mix = position - left
        start = samples[left]
        end = samples[right]
        if sum(start[i] * end[i] for i in range(4)) < 0.0:
            end = [-value for value in end]
        value = [start[i] * (1 - mix) + end[i] * mix for i in range(4)]
        output.append(_normalize(value))
    return output


def read_clip(clip: dict) -> dict:
    data_path = Path(clip["source"])
    data = data_path.read_bytes()
    segments, instructions = read_dict(data_path.with_suffix(".dict"))
    root_index = int(clip["instruction"])
    next_root = next((item.index for item in instructions[root_index + 1:] if item.family == 0x0170 and item.operation == 1 and item.size >= 0x50), len(instructions))
    block = instructions[root_index:next_root]
    flag_item = next((item for item in block if item.family == 0x0170 and item.operation == 3), None)
    flags = []
    if flag_item:
        start = absolute(flag_item, segments)
        flags = list(struct.unpack_from(f"<{flag_item.size // 4}I", data, start))
    frames = int(clip["frames"])
    bone_count = int(clip["bones"])
    markers = [item for item in block if item.opcode == 0x92017100]
    payloads = [item for item in block if item.family == 0x0171 and item.operation in (1, 2, 3, 0x12, 0x15)]
    tracks = [[[0.0, 0.0, 0.0, 1.0] for _ in range(frames)] for _ in range(bone_count)]
    position_tracks: list[list[list[float]] | None] = [None] * bone_count
    payload_index = 0
    # The first 0x017100 record is a sentinel.  Each following record's size
    # is the number of payload instructions belonging to the preceding bone.
    for bone_index, marker in enumerate(markers[1:bone_count + 1]):
        for item in payloads[payload_index:payload_index + marker.size]:
            start = absolute(item, segments)
            raw = data[start:start + item.size]
            if item.operation == 1:
                track_flags = flags[bone_index + 1] if bone_index + 1 < len(flags) else 0
                tracks[bone_index] = _decode_track(raw, track_flags, frames)
            elif item.operation == 2 and item.size in (12, frames * 12):
                rows = [list(row) for row in struct.iter_unpack("<3f", raw)]
                position_tracks[bone_index] = rows * frames if len(rows) == 1 else rows
        payload_index += marker.size
    translation_item = next((item for item in block if item.family == 0x0170 and item.operation == 8 and item.size >= frames * 12), None)
    translations = []
    if translation_item:
        start = absolute(translation_item, segments)
        translations = [list(row) for row in struct.iter_unpack("<3f", data[start:start + frames * 12])]
    return {"name": clip["name"], "frames": frames, "fps": 30, "tracks": tracks, "positionTracks": position_tracks, "rootTranslations": translations}


def write_json(path: Path, value: object) -> None:
    path.write_text(json.dumps(value, separators=(",", ":")), encoding="utf-8")
