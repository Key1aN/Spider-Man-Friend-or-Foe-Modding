// Maps Playground in the Debug Start destination table and traces the start-mode consumer.

import java.util.LinkedHashSet;
import java.util.Set;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class DumpPlaygroundRoute extends GhidraScript {
    private String cString(Address address) {
        if (address == null || address.getOffset() == 0) return "<null>";
        StringBuilder out = new StringBuilder();
        try {
            for (int i = 0; i < 160; ++i) {
                byte value = getByte(address.add(i));
                if (value == 0) break;
                if (value < 0x20 || value > 0x7e) return "<non-ascii>";
                out.append((char)value);
            }
        } catch (Exception e) { return "<unreadable>"; }
        return out.toString();
    }

    @Override
    protected void run() throws Exception {
        Address table = toAddr("00584928");
        println("===== DEBUG START DESTINATIONS =====");
        for (int i = 0; i < 0x67; ++i) {
            Address record = toAddr(Integer.toUnsignedLong(getInt(table.add(i * 4L))));
            Address name = toAddr(Integer.toUnsignedLong(getInt(record)));
            Address path = toAddr(Integer.toUnsignedLong(getInt(record.add(4))));
            String nameText = cString(name);
            String pathText = cString(path);
            if (pathText.toLowerCase().contains("playground") || nameText.toLowerCase().contains("playground")) {
                println(String.format("INDEX %d (0x%x) RECORD %s AREA 0x%x NAME %s PATH %s",
                    i, i, record, getInt(record.add(8)), nameText, pathText));
            }
        }

        Address startMode = toAddr("0069ecec");
        Set<Function> owners = new LinkedHashSet<>();
        println("===== START MODE REFERENCES =====");
        for (Reference ref : getReferencesTo(startMode)) {
            Function owner = getFunctionContaining(ref.getFromAddress());
            println(ref.getFromAddress() + "  " + (owner == null ? "<no function>" : owner.getName()));
            if (owner != null) owners.add(owner);
        }
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Function owner : owners) {
            DecompileResults result = decompiler.decompileFunction(owner, 60, monitor);
            println("===== " + owner.getName() + " " + owner.getEntryPoint() + " =====");
            if (result.decompileCompleted()) println(result.getDecompiledFunction().getC());
        }
        decompiler.dispose();
    }
}
