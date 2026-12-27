// Finds final-boss route/event strings and prints their reference owners.

import java.nio.charset.StandardCharsets;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class TraceNamedRouteEvents extends GhidraScript {
    private static final String[] NAMES = {
        "start_SpiderMan", "end_SpiderMan", "branch_SpiderMan",
        "OnEnter_Start", "OnEnter_End", "OnEnter_Branch", "MEETING_Mysterio"
    };

    @Override
    protected void run() throws Exception {
        Address min = currentProgram.getMinAddress();
        Address max = currentProgram.getMaxAddress();
        for (String name : NAMES) {
            byte[] bytes = name.getBytes(StandardCharsets.US_ASCII);
            Address cursor = min;
            while (cursor != null && cursor.compareTo(max) <= 0) {
                Address hit = currentProgram.getMemory().findBytes(cursor, max, bytes, null, true, monitor);
                if (hit == null) break;
                println("STRING " + name + " @ " + hit);
                for (Reference ref : getReferencesTo(hit)) {
                    Function owner = getFunctionContaining(ref.getFromAddress());
                    println("  REF " + ref.getFromAddress() + " " +
                        (owner == null ? "<no function>" : owner.getEntryPoint() + " " + owner.getName()));
                }
                cursor = hit.add(1);
            }
        }
    }
}
