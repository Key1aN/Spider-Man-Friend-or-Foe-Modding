import java.util.LinkedHashMap;
import java.util.Map;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.scalar.Scalar;

public class AnalyzeFrontendManager extends GhidraScript {
    private static final long[] OFFSETS = {0x404, 0x47c, 0x480, 0x4f0};

    @Override
    public void run() throws Exception {
        Map<Address, Function> found = new LinkedHashMap<>();
        InstructionIterator instructions = currentProgram.getListing().getInstructions(true);
        while (instructions.hasNext() && !monitor.isCancelled()) {
            Instruction instruction = instructions.next();
            boolean matched = false;
            for (int operand = 0; operand < instruction.getNumOperands() && !matched; operand++) {
                for (Object object : instruction.getOpObjects(operand)) {
                    if (!(object instanceof Scalar)) continue;
                    long value = ((Scalar)object).getUnsignedValue();
                    for (long wanted : OFFSETS) if (value == wanted) matched = true;
                }
            }
            if (!matched) continue;
            Function function = currentProgram.getFunctionManager().getFunctionContaining(instruction.getAddress());
            println("MATCH " + instruction.getAddress() + " " + instruction + " function=" +
                (function == null ? "null" : function.getEntryPoint()));
            if (function != null) found.put(function.getEntryPoint(), function);
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : found.values()) {
            println("\nFUNCTION " + function.getEntryPoint() + " " + function.getName());
            DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
            println(result.decompileCompleted() ? result.getDecompiledFunction().getC() :
                "DECOMPILE FAILED: " + result.getErrorMessage());
        }
        decompiler.dispose();
    }
}
