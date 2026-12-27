// Focused read-only decompilation of the scripted minion-spawn chain.

import java.util.LinkedHashSet;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class AnalyzeSpawnChain extends GhidraScript {
    private static final String[] TARGETS = {
        "004f110e", // spawn_minions script path
        "00500ad3", // actor creation call
        "004e7ae9", // named spawn-marker lookup
        "0045ce3a", // transform extraction
        "0045bb8d", // post-create setup
        "00500f03", // parallel scripted spawn path
        "0045af5d", // general object creation caller
        "0045de68"  // alternate object creation caller
        ,"004b9d69" // character type/name mapping
        ,"004b9f64" // character subtype/name mapping
        ,"004fc438" // character-id conversion used by scripted spawn
        ,"004fc871" // character-id conversion used by scripted spawn
    };

    @Override
    protected void run() throws Exception {
        Set<Function> functions = new LinkedHashSet<>();
        for (String text : TARGETS) {
            Address address = toAddr(text);
            Function function = getFunctionAt(address);
            if (function == null) {
                function = getFunctionContaining(address);
            }
            println("TARGET " + address + " => " + (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
            if (function != null) {
                functions.add(function);
                ReferenceIterator incoming = currentProgram.getReferenceManager().getReferencesTo(function.getEntryPoint());
                while (incoming.hasNext()) {
                    Reference ref = incoming.next();
                    Function caller = getFunctionContaining(ref.getFromAddress());
                    println("  IN " + ref.getFromAddress() + " " + ref.getReferenceType() + " from " +
                            (caller == null ? "<none>" : caller.getName() + "@" + caller.getEntryPoint()));
                }
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : functions) {
            println("\n===== " + function.getName() + " @ " + function.getEntryPoint() + " =====");
            DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
            if (result.decompileCompleted() && result.getDecompiledFunction() != null) {
                println(result.getDecompiledFunction().getC());
            } else {
                println("DECOMPILE_FAILED: " + result.getErrorMessage());
            }
        }
        decompiler.dispose();
    }
}
