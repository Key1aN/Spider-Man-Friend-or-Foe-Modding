import java.util.LinkedHashSet;
import java.util.Set;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class DumpWorldRouteConsumers extends GhidraScript {
    private Set<Function> owners(String address) {
        Set<Function> out = new LinkedHashSet<>();
        for (Reference reference : getReferencesTo(toAddr(address))) {
            Function owner = getFunctionContaining(reference.getFromAddress());
            if (owner != null) out.add(owner);
        }
        return out;
    }

    @Override
    protected void run() throws Exception {
        Set<Function> world = owners("006a9974");
        Set<Function> mode = owners("0069ecec");
        Set<Function> close = owners("00497932");
        println("world refs=" + world.size() + " mode refs=" + mode.size() + " close callers=" + close.size());
        Set<Function> selected = new LinkedHashSet<>(world);
        selected.retainAll(mode);
        selected.addAll(close);
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : selected) {
            println("===== " + function.getName() + " " + function.getEntryPoint() + " =====");
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
        }
        decompiler.dispose();
    }
}
