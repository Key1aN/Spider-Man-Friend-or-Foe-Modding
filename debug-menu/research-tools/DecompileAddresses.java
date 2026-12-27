// Decompile functions containing addresses passed to a Ghidra headless run.
// Example: -postScript DecompileAddresses.java 0x0040e838

import java.util.HashSet;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DecompileAddresses extends GhidraScript {
    @Override
    protected void run() throws Exception {
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        Set<Address> seen = new HashSet<>();

        for (String value : getScriptArgs()) {
            Address address = toAddr(value);
            Function function = getFunctionContaining(address);
            if (function == null) {
                println("No function containing " + address);
                continue;
            }
            if (!seen.add(function.getEntryPoint())) continue;

            println("\n===== " + function.getName() + " @ " + function.getEntryPoint() +
                    " (query " + address + ") =====");
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            if (!result.decompileCompleted()) {
                println("Decompile failed: " + result.getErrorMessage());
                continue;
            }
            println(result.getDecompiledFunction().getC());
        }
        decompiler.dispose();
    }
}
