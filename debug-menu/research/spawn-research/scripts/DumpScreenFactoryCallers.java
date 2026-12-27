import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.Reference;
import java.util.HashSet;
import java.util.Set;

public class DumpScreenFactoryCallers extends GhidraScript {
    private void decompile(DecompInterface decompiler, Function function, String label) {
        if (function == null) return;
        println("===== " + label + " " + function.getEntryPoint() + " " + function.getName() + " =====");
        DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
        if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
        else println("DECOMPILE FAILED: " + result.getErrorMessage());
    }

    private void assembly(Address address) {
        Function function = getFunctionAt(address);
        if (function == null) function = getFunctionContaining(address);
        println("===== ASSEMBLY " + address + " " + (function == null ? "<none>" : function.getName()) + " =====");
        if (function == null) return;
        InstructionIterator iterator = currentProgram.getListing().getInstructions(function.getBody(), true);
        while (iterator.hasNext()) {
            Instruction instruction = iterator.next();
            println(instruction.getAddress() + "  " + instruction.toString());
        }
    }

    @Override
    protected void run() throws Exception {
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        String[] targets = { "00498d7a", "00497867", "0049afd5", "00491b41", "004987c7", "0049882d" };
        for (String value : targets) {
            Address target = toAddr(value);
            println("===== REFERENCES TO " + target + " =====");
            Set<Address> seen = new HashSet<>();
            for (Reference reference : getReferencesTo(target)) {
                Function owner = getFunctionContaining(reference.getFromAddress());
                println(reference.getFromAddress() + " " + reference.getReferenceType() + " owner=" +
                        (owner == null ? "<data/no function>" : owner.getName() + "@" + owner.getEntryPoint()));
                if (owner != null && seen.add(owner.getEntryPoint())) decompile(decompiler, owner, "caller");
            }
            assembly(target);
        }
        decompiler.dispose();
    }
}
