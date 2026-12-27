// Ghidra headless post-script: print compact disassembly for transition glue.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class DumpTransitionAssembly extends GhidraScript {
    private static final long[][] RANGES = {
        {0x0049c3d0L, 0x0049c440L},
        {0x004d8f70L, 0x004d9240L},
        {0x004d94d0L, 0x004d9620L},
        {0x004da970L, 0x004daa00L},
        {0x004e2c13L, 0x004e2cb0L}
    };

    @Override
    public void run() throws Exception {
        long[] strings = {0x0056c65cL, 0x00576108L, 0x0057611cL, 0x0057613cL,
            0x00578624L, 0x00578630L, 0x00578640L};
        for (long value : strings) {
            Address address = toAddr(value);
            println("DATA " + address + " " + currentProgram.getListing().getDataAt(address));
        }
        for (long[] range : RANGES) {
            Address start = toAddr(range[0]);
            Address end = toAddr(range[1]);
            println("\nRANGE " + start + ".." + end);
            InstructionIterator instructions = currentProgram.getListing().getInstructions(start, true);
            while (instructions.hasNext()) {
                Instruction instruction = instructions.next();
                if (instruction.getAddress().compareTo(end) > 0) break;
                println(instruction.getAddress() + "  " + instruction);
            }
        }
    }
}
