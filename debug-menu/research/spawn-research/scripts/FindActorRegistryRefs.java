// Finds code touching fixed actor-pool globals and the eight-entry companion registry.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class FindActorRegistryRefs extends GhidraScript {
    private static final String[] TARGETS = {
        "005847e8", "005847f8", "005847fc", "00584800", "00584820",
        "00584904", "00584920", "00584924"
    };

    @Override
    protected void run() throws Exception {
        for (String text : TARGETS) {
            Address target = toAddr(text);
            println("TARGET " + target);
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(target);
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function function = getFunctionContaining(ref.getFromAddress());
                println(ref.getFromAddress() + " " + ref.getReferenceType() + " " +
                    (function == null ? "<none>" : function.getName() + "@" + function.getEntryPoint()));
            }
        }
    }
}
