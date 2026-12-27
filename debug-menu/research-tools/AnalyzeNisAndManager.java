import java.util.LinkedHashMap;
import java.util.Map;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.ReferenceManager;

public class AnalyzeNisAndManager extends GhidraScript {
    private static final String[] STRINGS = {
        "PlayNickFuryNisIntro", "PlayNickFuryNisEnding", "Nis_Personality",
        "WaitForNisPlayerStopped", "NISAnimProxy01", "Intro NIS fade out time"
    };
    private static final long[] ADDRESSES = {
        0x004d2445L, 0x004e2b94L, 0x004e2c13L, 0x00576b28L, 0x006a9900L
    };

    @Override
    public void run() throws Exception {
        Listing listing = currentProgram.getListing();
        ReferenceManager refs = currentProgram.getReferenceManager();
        FunctionManager funcs = currentProgram.getFunctionManager();
        Map<Address, Function> found = new LinkedHashMap<>();

        for (long value : ADDRESSES) {
            Address address = toAddr(value);
            Function function = funcs.getFunctionContaining(address);
            println("ADDRESS " + address + " function=" + (function == null ? "null" : function.getEntryPoint()));
            if (function != null) found.put(function.getEntryPoint(), function);
            ReferenceIterator incoming = refs.getReferencesTo(address);
            while (incoming.hasNext()) {
                Reference reference = incoming.next();
                Function owner = funcs.getFunctionContaining(reference.getFromAddress());
                println("  XREF " + reference.getFromAddress() + " type=" + reference.getReferenceType() +
                    " owner=" + (owner == null ? "null" : owner.getEntryPoint()));
                if (owner != null && value != 0x006a9900L) found.put(owner.getEntryPoint(), owner);
            }
        }

        DataIterator data = listing.getDefinedData(true);
        while (data.hasNext() && !monitor.isCancelled()) {
            Data item = data.next();
            String text;
            try { text = StringDataInstance.getStringDataInstance(item).getStringValue(); }
            catch (Exception ignored) { continue; }
            if (text == null || !wanted(text)) continue;
            println("STRING " + item.getAddress() + " " + text);
            ReferenceIterator incoming = refs.getReferencesTo(item.getAddress());
            while (incoming.hasNext()) {
                Reference reference = incoming.next();
                Function owner = funcs.getFunctionContaining(reference.getFromAddress());
                println("  XREF " + reference.getFromAddress() + " type=" + reference.getReferenceType() +
                    " owner=" + (owner == null ? "null" : owner.getEntryPoint()));
                if (owner != null) {
                    found.put(owner.getEntryPoint(), owner);
                }
                else {
                    ReferenceIterator second = refs.getReferencesTo(reference.getFromAddress());
                    while (second.hasNext()) {
                        Reference indirect = second.next();
                        Function indirectOwner = funcs.getFunctionContaining(indirect.getFromAddress());
                        println("    XREF2 " + indirect.getFromAddress() + " type=" + indirect.getReferenceType() +
                            " owner=" + (indirectOwner == null ? "null" : indirectOwner.getEntryPoint()));
                        if (indirectOwner != null) found.put(indirectOwner.getEntryPoint(), indirectOwner);
                    }
                }
            }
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

    private static boolean wanted(String text) {
        for (String candidate : STRINGS) if (text.equalsIgnoreCase(candidate)) return true;
        return false;
    }
}
