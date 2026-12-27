// Prints callers and all references to one or more function entry points.
// Usage: -postScript PrintFunctionReferences.java 004034f6 00403c11
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class PrintFunctionReferences extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        for (String arg : args) {
            long value = Long.parseUnsignedLong(arg.replace("0x", ""), 16);
            Address target = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(value);
            Function function = getFunctionAt(target);
            println("TARGET " + target + " " + (function == null ? "<no function>" : function.getName()));
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(target);
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function caller = getFunctionContaining(ref.getFromAddress());
                println("  " + ref.getReferenceType() + " from " + ref.getFromAddress() + " in " +
                    (caller == null ? "<no function>" : caller.getName() + " @ " + caller.getEntryPoint()));
            }
        }
    }
}
