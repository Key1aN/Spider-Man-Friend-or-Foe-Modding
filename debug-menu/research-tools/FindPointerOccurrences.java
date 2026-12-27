// Finds raw little-endian 32-bit pointer occurrences and references to each occurrence.
// Usage: -postScript FindPointerOccurrences.java 00571dac 00572a44
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.listing.Function;

public class FindPointerOccurrences extends GhidraScript {
    @Override
    public void run() throws Exception {
        for (String arg : getScriptArgs()) {
            long value = Long.parseUnsignedLong(arg.replace("0x", ""), 16);
            byte[] pattern = new byte[] {(byte)value, (byte)(value >> 8), (byte)(value >> 16), (byte)(value >> 24)};
            println("TARGET " + arg);
            for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
                if (!block.isInitialized()) continue;
                Address cursor = block.getStart();
                while (cursor != null && cursor.compareTo(block.getEnd()) <= 0) {
                    Address hit = currentProgram.getMemory().findBytes(cursor, block.getEnd(), pattern, null, true, monitor);
                    if (hit == null) break;
                    println("  HIT " + hit + " block=" + block.getName());
                    ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(hit);
                    while (refs.hasNext()) {
                        Reference ref = refs.next();
                        Function owner = getFunctionContaining(ref.getFromAddress());
                        println("    XREF " + ref.getFromAddress() + " " + ref.getReferenceType() + " owner=" +
                            (owner == null ? "null" : owner.getName() + "@" + owner.getEntryPoint()));
                    }
                    cursor = hit.add(1);
                }
            }
        }
    }
}
