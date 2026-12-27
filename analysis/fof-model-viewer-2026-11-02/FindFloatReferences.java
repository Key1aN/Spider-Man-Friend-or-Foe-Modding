import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.LinkedHashSet;
import java.util.Set;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class FindFloatReferences extends GhidraScript {
    private byte[] bytes(float value) {
        return ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(value).array();
    }

    @Override
    public void run() throws Exception {
        float[] values = {
            1.0f / 127.0f,
            1.0f / 128.0f,
            1.0f / 255.0f,
            1.0f / 32767.0f,
            1.0f / 32768.0f,
            127.0f,
            128.0f,
            32767.0f,
            32768.0f
        };
        Memory memory = currentProgram.getMemory();
        for (float value : values) {
            println("\nVALUE " + value);
            byte[] pattern = bytes(value);
            Address start = memory.getMinAddress();
            Set<Address> seen = new LinkedHashSet<>();
            while (start != null) {
                Address hit = memory.findBytes(start, pattern, null, true, monitor);
                if (hit == null || !seen.add(hit)) break;
                println("  HIT " + hit);
                ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(hit);
                while (refs.hasNext()) {
                    Reference ref = refs.next();
                    Function function = getFunctionContaining(ref.getFromAddress());
                    println("    REF " + ref.getFromAddress() + " " + ref.getReferenceType() +
                        " FUNCTION " + (function == null ? "<none>" : function.getEntryPoint()));
                }
                start = hit.next();
            }
        }
    }
}
