// Finds indirect calls to the actor slot-id virtual method (+0x33c).

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class FindSlotIdConsumers extends GhidraScript {
    @Override
    protected void run() throws Exception {
        InstructionIterator instructions = currentProgram.getListing().getInstructions(true);
        while (instructions.hasNext()) {
            Instruction instruction = instructions.next();
            String text = instruction.toString().toLowerCase();
            if (!text.contains("0x33c")) continue;
            Function function = getFunctionContaining(instruction.getAddress());
            println("SLOT_CALL " + instruction.getAddress() + " " + instruction + " in " +
                (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
            Instruction next = instruction.getNext();
            for (int i = 0; i < 8 && next != null; ++i, next = next.getNext()) {
                println("  NEXT " + next.getAddress() + " " + next);
            }
        }
    }
}
