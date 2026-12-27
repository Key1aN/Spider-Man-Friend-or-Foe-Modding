from __future__ import annotations

import importlib.util
from pathlib import Path
import struct
import sys


ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Game Files" / "Spider-Man - Friend or Foe" / "art"
TOOL_PATH = ROOT / "fof-research-toolkit" / "fof_tool.py"


def load_tool():
    spec = importlib.util.spec_from_file_location("fof_tool_animation_probe", TOOL_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {TOOL_PATH}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def words(blob: bytes, offset: int, size: int) -> list[int]:
    return list(struct.unpack_from(f"<{size // 4}I", blob, offset))


def main() -> None:
    tool = load_tool()
    names = tool.parse_hashid_bytes((ART / "hashid.bin").read_bytes())
    source = ART / "animation" / "linked" / "spidermangameplay.data"
    data, _, instructions, _, _, _ = tool.load_archive(source, None, ART / "hashid.bin")

    roots = [item for item in instructions if item.opcode == 0x12017001]
    print(f"roots={len(roots)}")
    for root_index, item in enumerate(roots):
        print(f"\nROOT {root_index}: offset=0x{item.value:X} size=0x{item.argument:X}")
        for index, value in enumerate(words(data, item.value, item.argument)):
            label = names.get(value, "")
            as_float = struct.unpack("<f", struct.pack("<I", value))[0]
            print(f"  +0x{index * 4:02X}: {value:08X} float={as_float: .7g} {label}")

    print("\nFIRST CLIP ALLOCATIONS")
    first_root_index = roots[0].index
    next_root_index = roots[1].index
    for item in instructions[first_root_index:next_root_index]:
        if item.high_byte != 0x12 or item.argument == 0:
            continue
        payload = data[item.value:item.value + item.argument]
        print(
            f"ins={item.index:03d} family=0x{item.family:04X} op=0x{item.operation:02X} "
            f"off=0x{item.value:05X} size=0x{item.argument:X}"
        )
        if item.argument <= 0x24:
            for index, value in enumerate(words(payload, 0, item.argument - item.argument % 4)):
                as_float = struct.unpack("<f", struct.pack("<I", value))[0]
                print(f"    +0x{index * 4:02X}: {value:08X} float={as_float: .7g}")
        elif item.argument == 0xE4:
            values = words(payload, 0, item.argument)
            print("    " + " ".join(f"{value:08X}" for value in values[:20]))
        else:
            print("    " + payload[:64].hex(" "))

    print("\nALL HASH-RESOLVED WORDS")
    for offset in range(0, len(data) - 3, 4):
        value = struct.unpack_from("<I", data, offset)[0]
        if value in names:
            print(f"0x{offset:05X} 0x{value:08X} {names[value]}")


if __name__ == "__main__":
    main()
