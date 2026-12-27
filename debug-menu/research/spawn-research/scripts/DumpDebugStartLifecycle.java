import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;

public class DumpDebugStartLifecycle extends GhidraScript {
    private void dumpFunction(DecompInterface decompiler, Address address, String label) throws Exception {
        Function function = getFunctionAt(address);
        if (function == null) function = getFunctionContaining(address);
        println("===== " + label + " " + address + " " +
                (function == null ? "<no function>" : function.getName()) + " =====");
        if (function == null) return;
        DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
        if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
        else println("DECOMPILE FAILED: " + result.getErrorMessage());
    }

    private void dumpReferences(Address target) {
        println("===== REFERENCES TO " + target + " =====");
        for (Reference reference : getReferencesTo(target)) {
            Function owner = getFunctionContaining(reference.getFromAddress());
            println(reference.getFromAddress() + " " + reference.getReferenceType() + " owner=" +
                    (owner == null ? "<data/no function>" : owner.getName() + "@" + owner.getEntryPoint()));
        }
    }

    private void dumpVtable(DecompInterface decompiler, Address base, int entries, String label) throws Exception {
        Memory memory = currentProgram.getMemory();
        println("===== VTABLE " + label + " " + base + " =====");
        for (int index = 0; index < entries; ++index) {
            Address slot = base.add(index * 4L);
            int raw = memory.getInt(slot);
            Address target = toAddr(Integer.toUnsignedLong(raw));
            Function function = getFunctionAt(target);
            println(String.format("[%02X] %s -> %s %s", index * 4, slot, target,
                    function == null ? "<no function>" : function.getName()));
            if (function != null) dumpFunction(decompiler, target, label + "+" + Integer.toHexString(index * 4));
        }
    }

    @Override
    protected void run() throws Exception {
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);

        dumpReferences(toAddr("0049afd5"));
        dumpReferences(toAddr("0049afff"));
        dumpReferences(toAddr("0049adc8"));
        dumpReferences(toAddr("0056c338"));
        dumpReferences(toAddr("0056c38c"));

        dumpVtable(decompiler, toAddr("0056c338"), 21, "DebugStart-primary");
        dumpVtable(decompiler, toAddr("0056c38c"), 8, "DebugStart-secondary");

        String[] important = {
            "0049afd5", "0049afff", "0049adc8", "0049af44", "0049ac4a",
            "00497867", "00498d7a", "004987a0", "004987c7", "0049882d",
            "00498ac6", "00497932", "00497aa7", "00491b41"
        };
        for (String value : important) dumpFunction(decompiler, toAddr(value), "important");

        decompiler.dispose();
    }
}
