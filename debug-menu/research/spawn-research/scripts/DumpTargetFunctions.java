import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class DumpTargetFunctions extends GhidraScript {
    @Override
    protected void run() throws Exception {
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (String value : getScriptArgs()) {
            Address address = toAddr(value);
            Function function = getFunctionAt(address);
            if (function == null) function = getFunctionContaining(address);
            println("===== TARGET " + value + " " + (function == null ? "<none>" : function.getName()) + " =====");
            if (function == null) continue;
            DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
            if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
            else println("DECOMPILE FAILED: " + result.getErrorMessage());
            println("----- ASSEMBLY -----");
            InstructionIterator iterator = currentProgram.getListing().getInstructions(function.getBody(), true);
            while (iterator.hasNext()) {
                Instruction instruction = iterator.next();
                println(instruction.getAddress() + "  " + instruction.toString());
            }
        }
        decompiler.dispose();
    }
}
