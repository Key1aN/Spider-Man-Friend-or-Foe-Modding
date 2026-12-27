// Dumps the retail Debug Start screen construction and callbacks.

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;

public class DumpDebugStart extends GhidraScript {
    private static final String[] TARGETS = { "0049882d", "00498ac6" };

    private void dumpFunction(DecompInterface decompiler, Address address) {
        Function function = getFunctionContaining(address);
        if (function == null) {
            println("NO FUNCTION AT " + address);
            return;
        }
        println("===== " + function.getName() + " " + function.getEntryPoint() + " (target " + address + ") =====");
        DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
        if (result.decompileCompleted()) {
            println(result.getDecompiledFunction().getC());
        } else {
            println("DECOMPILE FAILED: " + result.getErrorMessage());
        }
    }

    @Override
    protected void run() throws Exception {
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (String target : TARGETS) dumpFunction(decompiler, toAddr(target));

        Function factory = getFunctionContaining(toAddr("00499742"));
        DecompileResults factoryResult = decompiler.decompileFunction(factory, 60, monitor);
        String factoryCode = factoryResult.getDecompiledFunction().getC();
        int debugCase = factoryCode.indexOf("case 0x3f:");
        println("===== FACTORY CASE 63 =====");
        if (debugCase >= 0) {
            println(factoryCode.substring(debugCase, Math.min(factoryCode.length(), debugCase + 3500)));
        } else {
            println("CASE 63 NOT FOUND");
        }

        println("===== STRINGS AND REFERENCES =====");
        for (Data data : currentProgram.getListing().getDefinedData(true)) {
            Object value = data.getValue();
            if (!(value instanceof String)) continue;
            String text = ((String)value).toLowerCase();
            if (!text.contains("debugstart") && !text.contains("txtlevel") &&
                !text.contains("txtsidekick") && !text.contains("txtheading")) continue;
            println(data.getAddress() + "  " + value);
            for (Reference ref : getReferencesTo(data.getAddress())) {
                Function owner = getFunctionContaining(ref.getFromAddress());
                println("  REF " + ref.getFromAddress() + "  " + (owner == null ? "<no function>" : owner.getName()));
            }
        }

        decompiler.dispose();
    }
}
