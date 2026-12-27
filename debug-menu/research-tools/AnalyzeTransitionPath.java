// Ghidra headless post-script: focused level-transition control-flow dump.

import java.util.LinkedHashMap;
import java.util.Map;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.ReferenceManager;

public class AnalyzeTransitionPath extends GhidraScript {
    private static final long[] TARGETS = {
        0x004d2301L, 0x004d36bbL, 0x004d8fc0L, 0x004d9d52L,
        0x004da986L, 0x004e2c13L, 0x004e3e69L, 0x004e3ecbL
    };

    @Override
    public void run() throws Exception {
        FunctionManager functions = currentProgram.getFunctionManager();
        ReferenceManager references = currentProgram.getReferenceManager();
        Map<Address, Function> selected = new LinkedHashMap<>();

        for (long value : TARGETS) {
            Address address = toAddr(value);
            Function function = functions.getFunctionContaining(address);
            if (function == null) {
                println("MISSING " + address);
                continue;
            }
            selected.put(function.getEntryPoint(), function);
            println("TARGET " + address + " -> " + function.getEntryPoint() + " " + function.getName());
            ReferenceIterator incoming = references.getReferencesTo(function.getEntryPoint());
            while (incoming.hasNext()) {
                Reference reference = incoming.next();
                Function caller = functions.getFunctionContaining(reference.getFromAddress());
                println("  CALLER " + reference.getFromAddress() + " " +
                    (caller == null ? "<none>" : caller.getEntryPoint() + " " + caller.getName()));
                if (caller != null) selected.put(caller.getEntryPoint(), caller);
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : selected.values()) {
            println("\nFUNCTION " + function.getEntryPoint() + " " + function.getName());
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            println(result.decompileCompleted() ? result.getDecompiledFunction().getC() :
                "DECOMPILE FAILED: " + result.getErrorMessage());
        }
        decompiler.dispose();
    }
}
