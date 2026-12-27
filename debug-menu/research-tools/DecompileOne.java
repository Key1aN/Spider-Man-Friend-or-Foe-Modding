// Ghidra headless post-script: decompile one address supplied as a hex argument.

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DecompileOne extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length != 1) throw new IllegalArgumentException("Expected one hex address");
        Address address = toAddr(Long.decode(args[0]));
        Function function = currentProgram.getFunctionManager().getFunctionContaining(address);
        if (function == null) throw new IllegalArgumentException("No function at " + address);
        println("FUNCTION " + function.getEntryPoint() + " " + function.getName());
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
        println(result.decompileCompleted() ? result.getDecompiledFunction().getC() :
            "DECOMPILE FAILED: " + result.getErrorMessage());
        decompiler.dispose();
    }
}
