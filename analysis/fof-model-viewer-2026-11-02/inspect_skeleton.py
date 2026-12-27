from __future__ import annotations

import importlib.util
from pathlib import Path
import struct
import sys


ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Game Files" / "Spider-Man - Friend or Foe" / "art"
TOOL_PATH = ROOT / "fof-research-toolkit" / "fof_tool.py"


def load_tool():
    spec = importlib.util.spec_from_file_location("fof_tool_skeleton_probe", TOOL_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {TOOL_PATH}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def main() -> None:
    tool = load_tool()
    source = ART / "characters" / "spiderman.data"
    data, _, instructions, names, _, _ = tool.load_archive(source, None, ART / "hashid.bin")
    records = {
        item.operation: item
        for item in instructions
        if item.family == 0x0180 and item.high_byte == 0x12
    }
    for operation, item in sorted(records.items()):
        payload = data[item.value:item.value + item.argument]
        print(f"\nOP 0x{operation:02X} offset=0x{item.value:X} size=0x{item.argument:X}")
        if operation == 0x03:
            for index, (value,) in enumerate(struct.iter_unpack("<I", payload)):
                print(f"{index:3}: 0x{value:08X} {names.get(value, '')}")
        elif item.argument % 4 == 0 and operation != 0x10:
            values = [value[0] for value in struct.iter_unpack("<I", payload)]
            print(" ".join(str(value) for value in values))
        elif operation == 0x10:
            values = list(struct.iter_unpack("<3f", payload[: len(payload) // 12 * 12]))
            for index, value in enumerate(values):
                print(f"{index:3}: {value[0]: .6f} {value[1]: .6f} {value[2]: .6f}")
        else:
            print(payload.hex(" "))


if __name__ == "__main__":
    main()
