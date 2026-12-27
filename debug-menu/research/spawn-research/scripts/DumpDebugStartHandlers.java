import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DumpDebugStartHandlers extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] targets = {
            "004978cc", "0041545a", "004977f5", "00415490", "004977ff",
            "0049afd5", "0049af44", "0049adc8", "0049afff", "00491b41",
            "00497aa7", "00497932"
        };
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (String value : targets) {
            Address address = toAddr(value);
            Function function = getFunctionAt(address);
            if (function == null) {
                disassemble(address);
                function = createFunction(address, "DebugStart_" + value);
            }
            println("===== " + value + " " + (function == null ? "<no function>" : function.getName()) + " =====");
            if (function != null) {
                DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
                if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
                else println(result.getErrorMessage());
            }
        }
        decompiler.dispose();
    }
}
