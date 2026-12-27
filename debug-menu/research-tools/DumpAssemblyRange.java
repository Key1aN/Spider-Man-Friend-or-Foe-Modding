// Dumps a caller-selected instruction range.
// Usage: -postScript DumpAssemblyRange.java 0045a6b0 0045a7b0
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class DumpAssemblyRange extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length != 2) {
            printerr("Expected start and end addresses");
            return;
        }
        Address start = toAddr(Long.parseUnsignedLong(args[0].replace("0x", ""), 16));
        Address end = toAddr(Long.parseUnsignedLong(args[1].replace("0x", ""), 16));
        InstructionIterator instructions = currentProgram.getListing().getInstructions(start, true);
        while (instructions.hasNext()) {
            Instruction instruction = instructions.next();
            if (instruction.getAddress().compareTo(end) > 0) break;
            println(instruction.getAddress() + "  " + instruction);
        }
    }
}
