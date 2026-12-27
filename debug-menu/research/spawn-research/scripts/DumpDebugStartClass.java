// Dumps Debug Start vtables and class methods.

import java.util.LinkedHashSet;
import java.util.Set;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DumpDebugStartClass extends GhidraScript {
    private void collectTable(String name, String addressText, int slots, Set<Address> methods) throws Exception {
        Address table = toAddr(addressText);
        println("===== " + name + " " + table + " =====");
        for (int i = 0; i < slots; ++i) {
            Address slot = table.add(i * 4L);
            long raw = Integer.toUnsignedLong(getInt(slot));
            Address target = toAddr(raw);
            Function function = getFunctionAt(target);
            println(String.format("+0x%02x  %s  %s", i * 4, target,
                function == null ? "<not function>" : function.getName()));
            if (function != null) methods.add(target);
        }
    }

    @Override
    protected void run() throws Exception {
        Set<Address> methods = new LinkedHashSet<>();
        collectTable("PRIMARY VTABLE", "0056c338", 21, methods);
        collectTable("SECONDARY TABLE", "0056c38c", 16, methods);
        methods.add(toAddr("0049ac73"));
        methods.add(toAddr("0049ad07"));

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Address address : methods) {
            Function function = getFunctionContaining(address);
            if (function == null) continue;
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            println("===== " + function.getName() + " " + function.getEntryPoint() + " =====");
            if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
            else println("DECOMPILE FAILED: " + result.getErrorMessage());
        }
        decompiler.dispose();
    }
}
