from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "mods" / "playable-mysterio" / "research_deps"))
import capstone
import pefile

path = Path(sys.argv[1])
pe = pefile.PE(str(path), fast_load=True)
image_base = pe.OPTIONAL_HEADER.ImageBase
text = next(section for section in pe.sections if section.Name.rstrip(b"\0") == b".text")
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True
history = []

def field(ins, operand):
    if operand.type != capstone.x86.X86_OP_MEM or operand.mem.index:
        return None
    base = ins.reg_name(operand.mem.base)
    if base in {"", "esp", "ebp", "eip"} or not 0 <= operand.mem.disp <= 0x1000:
        return None
    return operand.mem.base, operand.mem.disp

for ins in md.disasm(text.get_data(), image_base + text.VirtualAddress):
    if ins.mnemonic in {"fst", "fstp"} and ins.operands:
        target = field(ins, ins.operands[0])
        if target:
            loads = [x for x in history[-14:] if x.mnemonic == "fld" and x.operands and
                     field(x, x.operands[0]) == target]
            subtracts = [x for x in history[-12:] if x.mnemonic in {"fsub", "fsubp", "fsubr", "fsubrp", "fisub", "fisubr"}]
            if loads and subtracts:
                print(f"0x{ins.address:08x} {ins.mnemonic} {ins.op_str} "
                      f"after 0x{subtracts[-1].address:08x} {subtracts[-1].mnemonic} {subtracts[-1].op_str} "
                      f"load 0x{loads[-1].address:08x}")
    history.append(ins)
    history = history[-16:]
