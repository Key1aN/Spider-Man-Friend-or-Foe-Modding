// Finds Character methods that reference the per-actor slot array at +0x1c0.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class FindActorSlotArrays extends GhidraScript {
    @Override
    protected void run() throws Exception {
        InstructionIterator instructions = currentProgram.getListing().getInstructions(true);
        while (instructions.hasNext()) {
            Instruction instruction = instructions.next();
            String text = instruction.toString().toLowerCase();
            if (!text.contains("0x1c0")) continue;
            Function function = getFunctionContaining(instruction.getAddress());
            println(instruction.getAddress() + " " + instruction + " in " +
                (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
        }
    }
}
