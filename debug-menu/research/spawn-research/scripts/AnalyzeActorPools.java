// Read-only analysis of the actor factory, its pool selectors, and manager registries.

import java.util.LinkedHashSet;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class AnalyzeActorPools extends GhidraScript {
    private static final String[] TARGETS = {
        "00491a59",
        "0049207c",
        "00491a7a",
        "004920a5"
    };

    private void printIncoming(Function function) {
        ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(function.getEntryPoint());
        while (refs.hasNext()) {
            Reference ref = refs.next();
            Function caller = getFunctionContaining(ref.getFromAddress());
            println("  IN " + ref.getFromAddress() + " " + ref.getReferenceType() + " from " +
                (caller == null ? "<none>" : caller.getName() + "@" + caller.getEntryPoint()));
        }
    }

    @Override
    protected void run() throws Exception {
        Set<Function> functions = new LinkedHashSet<>();
        for (String text : TARGETS) {
            Address address = toAddr(text);
            Function function = getFunctionAt(address);
            if (function == null) function = getFunctionContaining(address);
            println("TARGET " + address + " => " +
                (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
            if (function != null) functions.add(function);
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : functions) {
            println("\n===== " + function.getName() + " @ " + function.getEntryPoint() + " =====");
            DecompileResults result = decompiler.decompileFunction(function, 120, monitor);
            if (result.decompileCompleted() && result.getDecompiledFunction() != null) {
                println(result.getDecompiledFunction().getC());
            } else {
                println("DECOMPILE_FAILED: " + result.getErrorMessage());
            }
        }
        decompiler.dispose();
    }
}
