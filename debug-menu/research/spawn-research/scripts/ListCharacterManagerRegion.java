// Lists functions and incoming callers in the CharacterManager implementation region.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class ListCharacterManagerRegion extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Address start = toAddr("0045c000");
        Address end = toAddr("0045f000");
        FunctionIterator functions = currentProgram.getFunctionManager().getFunctions(start, true);
        while (functions.hasNext()) {
            Function function = functions.next();
            if (function.getEntryPoint().compareTo(end) >= 0) break;
            println("FUNC " + function.getEntryPoint() + " body=" + function.getBody().getNumAddresses() +
                " name=" + function.getName());
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(function.getEntryPoint());
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function caller = getFunctionContaining(ref.getFromAddress());
                println("  IN " + ref.getFromAddress() + " " + ref.getReferenceType() + " from " +
                    (caller == null ? "<none>" : caller.getEntryPoint().toString()));
            }
        }
    }
}
