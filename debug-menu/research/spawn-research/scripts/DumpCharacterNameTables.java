// Dumps candidate static character-name registry entries and references to the
// live loaded-resource registry.

import java.util.LinkedHashSet;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class DumpCharacterNameTables extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Memory memory = currentProgram.getMemory();
        println("===== DWORD TABLE 00589D00..0058A600 =====");
        for (Address at = toAddr("00589d00"); at.compareTo(toAddr("0058a600")) < 0; at = at.add(4)) {
            int raw = memory.getInt(at);
            Address target = toAddr(Integer.toUnsignedLong(raw));
            Data data = currentProgram.getListing().getDefinedDataAt(target);
            String text = null;
            if (data != null && data.hasStringValue() && data.getValue() instanceof String)
                text = (String)data.getValue();
            if (text != null)
                println(at + " -> " + target + " :: " + text);
        }

        Set<Function> functions = new LinkedHashSet<>();
        Address registry = toAddr("006a8808");
        for (int offset = 0; offset <= 0x318; offset += 4) {
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(registry.add(offset));
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function function = getFunctionContaining(ref.getFromAddress());
                if (function != null) functions.add(function);
            }
        }
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function function : functions) {
            println("\n===== REGISTRY USER " + function.getName() + " @ " + function.getEntryPoint() + " =====");
            DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
            if (result.decompileCompleted() && result.getDecompiledFunction() != null)
                println(result.getDecompiledFunction().getC());
        }
        decompiler.dispose();
    }
}
