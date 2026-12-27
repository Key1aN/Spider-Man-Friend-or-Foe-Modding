from __future__ import annotations

import importlib.util
from pathlib import Path
import struct
import sys
import tempfile
import unittest


TOOL_PATH = Path(__file__).parents[1] / "fof_tool.py"
SPEC = importlib.util.spec_from_file_location("fof_tool", TOOL_PATH)
assert SPEC is not None and SPEC.loader is not None
fof_tool = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = fof_tool
SPEC.loader.exec_module(fof_tool)


def make_dds(width: int, height: int, mip_count: int, fourcc: bytes) -> bytes:
    header = bytearray(128)
    header[0:4] = b"DDS "
    struct.pack_into("<I", header, 4, 124)
    struct.pack_into("<I", header, 8, 0x00021007)
    struct.pack_into("<I", header, 12, height)
    struct.pack_into("<I", header, 16, width)
    struct.pack_into("<I", header, 28, mip_count)
    struct.pack_into("<I", header, 76, 32)
    struct.pack_into("<I", header, 80, 4)
    header[84:88] = fourcc
    struct.pack_into("<I", header, 108, 0x00401008)

    block_size = 8 if fourcc == b"DXT1" else 16
    payload_size = 0
    mip_width, mip_height = width, height
    for _ in range(mip_count):
        payload_size += (
            max(1, (mip_width + 3) // 4)
            * max(1, (mip_height + 3) // 4)
            * block_size
        )
        mip_width = max(1, mip_width // 2)
        mip_height = max(1, mip_height // 2)
    return bytes(header) + bytes((index & 0xFF for index in range(payload_size)))


def make_hashid(entries: list[tuple[int, str]]) -> bytes:
    strings = bytearray()
    table = bytearray()
    for resource_hash, name in entries:
        table += struct.pack("<II", resource_hash, len(strings))
        strings += name.encode("utf-8") + b"\0"
    return struct.pack("<I", len(entries)) + bytes(table) + bytes(strings)


def make_dict(data_size: int) -> bytes:
    header = bytearray(0x50)
    struct.pack_into("<4I", header, 0, fof_tool.DICT_MAGIC, 0x108, 2, data_size)
    struct.pack_into("<2I", header, 0x10, data_size, 0x10)
    instruction = struct.pack("<3I", 0x0401B603, data_size - 0x40, 0x40)
    return bytes(header) + instruction


class FoFToolTests(unittest.TestCase):
    def setUp(self) -> None:
        self.hash_a = 0x6F08F6E9
        self.hash_b = 0x605DF35A
        self.dds_a = make_dds(16, 16, 3, b"DXT1")
        self.dds_b = make_dds(8, 8, 2, b"DXT5")

        table_size = 0x40
        record_a = struct.pack(
            "<8I",
            self.hash_a,
            (16 << 16) | 16,
            0,
            0,
            0xFFFFFFFF,
            0,
            len(self.dds_a),
            0x0043FFFF,
        )
        record_b = struct.pack(
            "<8I",
            self.hash_b,
            (8 << 16) | 8,
            0,
            0,
            0xFFFFFFFF,
            len(self.dds_a),
            len(self.dds_b),
            0x0043FFFF,
        )
        self.data = record_a + record_b + self.dds_a + self.dds_b
        assert len(record_a + record_b) == table_size

    def test_dictionary_header_and_instruction(self) -> None:
        header, instructions = fof_tool.parse_dict_bytes(make_dict(len(self.data)))
        self.assertEqual(header.data_size, len(self.data))
        self.assertEqual(header.segments[0].size, len(self.data))
        self.assertEqual(header.instruction_count, 1)
        self.assertEqual(instructions[0].opcode, 0x0401B603)

    def test_hashid_mapping(self) -> None:
        parsed = fof_tool.parse_hashid_bytes(
            make_hashid(
                [
                    (self.hash_a, "spiderman/spider_head"),
                    (self.hash_b, "spiderman/maskweb_arm"),
                ]
            )
        )
        self.assertEqual(parsed[self.hash_a], "spiderman/spider_head")
        self.assertEqual(parsed[self.hash_b], "spiderman/maskweb_arm")

    def test_texture_detection_naming_and_extraction(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            data_path = root / "character.data"
            dict_path = root / "character.dict"
            hashid_path = root / "hashid.bin"
            output_path = root / "output"
            data_path.write_bytes(self.data)
            dict_path.write_bytes(make_dict(len(self.data)))
            hashid_path.write_bytes(
                make_hashid(
                    [
                        (self.hash_a, "spiderman/spider_head"),
                        (self.hash_b, "spiderman/maskweb_arm"),
                    ]
                )
            )

            report = fof_tool.extract_textures(
                data_path, output_path, dict_path, hashid_path
            )
            self.assertEqual(report["texture_count"], 2)
            self.assertEqual(report["named_texture_count"], 2)
            self.assertEqual(
                (output_path / "spiderman" / "spider_head.dds").read_bytes(),
                self.dds_a,
            )
            self.assertEqual(
                (output_path / "spiderman" / "maskweb_arm.dds").read_bytes(),
                self.dds_b,
            )
            self.assertTrue((output_path / "manifest.json").is_file())

    def test_bone_sequence_detection(self) -> None:
        bone_names = ["bip01", "bip01 pelvis", "bip01 spine", "bip01 head"]
        hashes = [0x10000000 + index for index in range(len(bone_names))]
        names = dict(zip(hashes, bone_names))
        data = b"prefix00" + struct.pack("<4I", *hashes) + b"suffix00"
        sequences = fof_tool.find_bone_sequences(data, names, minimum_length=4)
        self.assertEqual(len(sequences), 1)
        self.assertEqual(sequences[0]["offset"], 8)
        self.assertEqual(sequences[0]["bones"], bone_names)

    def test_primary_bone_sequence_requires_canonical_root(self) -> None:
        names = {
            1: "bip01",
            2: "bip01 pelvis",
            3: "bip01 spine",
            4: "bip01 head",
            5: "bip01 l hand",
            6: "bip01 r hand",
            7: "bip01 l foot",
            8: "bip01 r foot",
            9: "bip01 neck",
        }
        rooted = struct.pack("<8I", 1, 2, 3, 4, 5, 6, 7, 8)
        lookup = struct.pack("<9I", 2, 3, 4, 5, 6, 7, 8, 9, 3)
        item = fof_tool.primary_bone_sequence(rooted + b"stop" + lookup, names)
        self.assertIsNotNone(item)
        assert item is not None
        self.assertEqual(
            item["bones"],
            [
                "bip01",
                "bip01 pelvis",
                "bip01 spine",
                "bip01 head",
                "bip01 l hand",
                "bip01 r hand",
                "bip01 l foot",
                "bip01 r foot",
            ],
        )


if __name__ == "__main__":
    unittest.main()
