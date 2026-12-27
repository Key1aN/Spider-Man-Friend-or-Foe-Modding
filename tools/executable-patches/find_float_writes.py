from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "mods" / "playable-mysterio" / "research_deps"))
import capstone
import pefile

path = Path(sys.argv[1])
pe = pefile.PE(str(path), fast_load=True)
image_base = pe.OPTIONAL_HEADER.ImageBase
text = next(section for section in pe.sections if section.Name.rstrip(b"\0") == b".text")
data = text.get_data()
base = image_base + text.VirtualAddress
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True
history = []
for ins in md.disasm(data, base):
    if ins.mnemonic not in {"movss", "subss", "addss", "mulss"} or not ins.operands:
        history.append(ins)
        history = history[-10:]
        continue
    dst = ins.operands[0]
    if dst.type != capstone.x86.X86_OP_MEM:
        history.append(ins)
        history = history[-10:]
        continue
    mem = dst.mem
    base_name = ins.reg_name(mem.base)
    if base_name in {"esp", "ebp", "eip"} or mem.index:
        continue
    if 0 <= mem.disp <= 0x1000:
        if len(ins.operands) >= 2 and ins.operands[1].type == capstone.x86.X86_OP_REG:
            source_reg = ins.operands[1].reg
            recent_math = [x for x in history[-6:] if x.mnemonic == "subss" and x.operands and
                           x.operands[0].type == capstone.x86.X86_OP_REG and x.operands[0].reg == source_reg]
            recent_load = [x for x in history[-8:] if x.mnemonic == "movss" and len(x.operands) >= 2 and
                           x.operands[0].type == capstone.x86.X86_OP_REG and x.operands[0].reg == source_reg and
                           x.operands[1].type == capstone.x86.X86_OP_MEM and
                           x.operands[1].mem.base == mem.base and x.operands[1].mem.disp == mem.disp]
            if recent_math and recent_load:
                math = recent_math[-1]
                print(f"0x{ins.address:08x} {ins.mnemonic:5} {ins.op_str} after 0x{math.address:08x} {math.mnemonic} {math.op_str}")
    history.append(ins)
    history = history[-10:]
