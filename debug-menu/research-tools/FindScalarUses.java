// Finds instructions containing a requested scalar operand.
// Usage: -postScript FindScalarUses.java 1d0
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.AddressSetView;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.scalar.Scalar;

public class FindScalarUses extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        long wanted = Long.parseUnsignedLong(args[0].replace("0x", ""), 16);
        AddressSetView memory = currentProgram.getMemory().getExecuteSet();
        InstructionIterator instructions = currentProgram.getListing().getInstructions(memory, true);
        while (instructions.hasNext()) {
            Instruction instruction = instructions.next();
            boolean match = false;
            for (int operand = 0; operand < instruction.getNumOperands() && !match; ++operand) {
                for (Object object : instruction.getOpObjects(operand)) {
                    if (object instanceof Scalar && ((Scalar)object).getUnsignedValue() == wanted) {
                        match = true;
                        break;
                    }
                }
            }
            if (match) println(instruction.getAddress() + "  " + instruction);
        }
    }
}
