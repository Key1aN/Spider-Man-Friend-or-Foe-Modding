// Finds actor-spawn-related strings, their incoming references, and decompiles
// the containing procedures. Intended for read-only headless analysis.

import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class FindSpawnEvidence extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Listing listing = currentProgram.getListing();
        Set<Function> functions = new LinkedHashSet<>();

        println("PROGRAM=" + currentProgram.getName());
        println("MD5=" + currentProgram.getExecutableMD5());

        for (Data data : listing.getDefinedData(true)) {
            if (!data.hasStringValue()) {
                continue;
            }
            Object value = data.getValue();
            if (!(value instanceof String)) {
                continue;
            }
            String text = (String)value;
            String lower = text.toLowerCase(Locale.ROOT);
            if (!(lower.contains("spawn") || lower.contains("minion") ||
                  lower.contains("despawn") || lower.contains("remove_actor") ||
                  lower.contains("create_actor"))) {
                continue;
            }

            Address address = data.getAddress();
            println("STRING " + address + " :: " + text.replace('\n', ' '));
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(address);
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Address from = ref.getFromAddress();
                Function function = currentProgram.getFunctionManager().getFunctionContaining(from);
                println("  XREF " + from + " type=" + ref.getReferenceType() +
                        " function=" + (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
                if (function != null) {
                    functions.add(function);
                }
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : functions) {
            if (monitor.isCancelled()) {
                break;
            }
            println("\n===== FUNCTION " + function.getName() + " @ " + function.getEntryPoint() + " =====");
            DecompileResults results = decompiler.decompileFunction(function, 60, monitor);
            if (results.decompileCompleted() && results.getDecompiledFunction() != null) {
                println(results.getDecompiledFunction().getC());
            } else {
                println("DECOMPILE_FAILED: " + results.getErrorMessage());
            }
        }
        decompiler.dispose();
    }
}
