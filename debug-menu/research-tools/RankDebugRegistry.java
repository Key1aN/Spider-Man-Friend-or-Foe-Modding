// Ghidra headless post-script: recover the game's scalar tuning/debug records
// with their runtime storage addresses and direct static usage counts.

import java.io.PrintWriter;
import java.util.HashSet;
import java.util.Set;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class RankDebugRegistry extends GhidraScript {
    private static final long DATA_MIN = 0x00582000L;
    private static final long DATA_MAX = 0x00595400L;
    private static final long BOOL_HANDLER = 0x00560370L;
    private static final long FLOAT_HANDLER = 0x0055F8F8L;
    private static final long INT_HANDLER = 0x0055F17CL;

    @Override
    public void run() throws Exception {
        if (getScriptArgs().length != 1) throw new IllegalArgumentException("Expected output path");
        Memory memory = currentProgram.getMemory();
        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            out.println("KIND\tMETA\tVALUE\tHANDLER\tDEFAULT\tXREFS\tFUNCTIONS\tNAME");
            for (long meta = DATA_MIN; meta < DATA_MAX && !monitor.isCancelled(); meta += 4) {
                long handler;
                long namePointer;
                try {
                    handler = uint(memory.getInt(toAddr(meta + 4)));
                    namePointer = uint(memory.getInt(toAddr(meta + 8)));
                }
                catch (Exception ignored) { continue; }
                String kind = handler == BOOL_HANDLER ? "BOOL" :
                              handler == FLOAT_HANDLER ? "FLOAT" :
                              handler == INT_HANDLER ? "INT" : null;
                if (kind == null || namePointer < 0x00556000L || namePointer >= 0x00582000L) continue;
                if (!zero(memory, meta + 12) || !zero(memory, meta + 16)) continue;
                String name = ascii(memory, namePointer, 120);
                if (name == null) continue;

                // Four-byte registry values begin at the following 20-byte
                // record boundary. Known double exceptions are corrected by
                // the consumer using the Cheat Engine/live evidence.
                long value = meta + 0x14;
                long defaultBits;
                try { defaultBits = uint(memory.getInt(toAddr(value))); }
                catch (Exception ignored) { continue; }
                int xrefs = 0;
                Set<Address> functions = new HashSet<>();
                ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(toAddr(value));
                while (refs.hasNext()) {
                    Reference ref = refs.next();
                    xrefs++;
                    Function function = currentProgram.getFunctionManager().getFunctionContaining(ref.getFromAddress());
                    if (function != null) functions.add(function.getEntryPoint());
                }
                out.printf("%s\t%08X\t%08X\t%08X\t%08X\t%d\t%d\t%s%n",
                    kind, meta, value, handler, defaultBits, xrefs, functions.size(), clean(name));
            }
        }
    }

    private boolean zero(Memory memory, long address) {
        try { return memory.getInt(toAddr(address)) == 0; }
        catch (Exception ignored) { return false; }
    }

    private String ascii(Memory memory, long address, int maximum) {
        StringBuilder text = new StringBuilder();
        try {
            for (int index = 0; index < maximum; index++) {
                int value = memory.getByte(toAddr(address + index)) & 0xff;
                if (value == 0) return text.length() >= 2 ? text.toString() : null;
                if (value < 0x20 || value > 0x7e) return null;
                text.append((char)value);
            }
        }
        catch (Exception ignored) { return null; }
        return null;
    }

    private static long uint(int value) { return value & 0xffffffffL; }
    private static String clean(String value) {
        return value.replace('\t', ' ').replace('\r', ' ').replace('\n', ' ');
    }
}
