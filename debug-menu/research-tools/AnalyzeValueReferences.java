// Ghidra headless post-script: show direct readers/writers and decompile every
// function containing a reference to selected registry storage addresses.

import java.util.LinkedHashMap;
import java.util.Map;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class AnalyzeValueReferences extends GhidraScript {
    @Override
    public void run() throws Exception {
        Map<Address, Function> functions = new LinkedHashMap<>();
        for (String argument : getScriptArgs()) {
            Address target = toAddr(Long.decode(argument));
            println("TARGET " + target);
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(target);
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function function = currentProgram.getFunctionManager().getFunctionContaining(ref.getFromAddress());
                println("  REF " + ref.getFromAddress() + " " + ref.getReferenceType() + " FUNCTION " +
                    (function == null ? "<none>" : function.getEntryPoint() + " " + function.getName()));
                if (function != null) functions.put(function.getEntryPoint(), function);
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : functions.values()) {
            println("\nFUNCTION " + function.getEntryPoint() + " " + function.getName());
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            println(result.decompileCompleted() ? result.getDecompiledFunction().getC() :
                "DECOMPILE FAILED: " + result.getErrorMessage());
        }
        decompiler.dispose();
    }
}
