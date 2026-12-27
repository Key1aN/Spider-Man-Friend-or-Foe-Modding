// Dumps focused instruction windows used by the current native transition research.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;

public class DumpAllocatorContext extends GhidraScript {
    private static final String[][] RANGES = {
        {"0049adc8", "0049af66"},
        {"0049afd5", "0049b050"}
    };

    @Override
    protected void run() throws Exception {
        for (String[] range : RANGES) {
            Address cursor = toAddr(range[0]);
            Address end = toAddr(range[1]);
            println("===== " + cursor + ".." + end + " =====");
            while (cursor.compareTo(end) <= 0) {
                Instruction instruction = getInstructionAt(cursor);
                if (instruction == null) {
                    cursor = cursor.add(1);
                    continue;
                }
                println(instruction.getAddress() + "  " + instruction.toString());
                cursor = instruction.getMaxAddress().add(1);
            }
        }
    }
}
