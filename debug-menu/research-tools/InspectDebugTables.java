// Ghidra headless post-script: inventory string-backed runtime registry records
// and inspect the developer action table around 0x0058A900.

import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class InspectDebugTables extends GhidraScript {
    private static final long IMAGE_MIN = 0x00400000L;
    private static final long IMAGE_MAX = 0x006B0000L;
    private static final long DATA_MIN = 0x00582000L;
    private static final long DATA_MAX = 0x006AC000L;

    @Override
    public void run() throws Exception {
        String outputPath = getScriptArgs().length > 0 ? getScriptArgs()[0] : null;
        PrintWriter out = outputPath == null ? new PrintWriter(System.out, true) : new PrintWriter(outputPath, "UTF-8");
        try {
            inventoryStringBackedRecords(out);
            dumpDeveloperActionTable(out);
        }
        finally {
            out.flush();
            if (outputPath != null) out.close();
        }
    }

    private void inventoryStringBackedRecords(PrintWriter out) throws Exception {
        Memory memory = currentProgram.getMemory();
        List<String> rows = new ArrayList<>();
        Set<Long> seen = new HashSet<>();
        // Common record layout: value[4], handler/vtable[4], name pointer[4],
        // two zero dwords. Eight-byte values use the same tail after value[8].
        for (long valueAddress = DATA_MIN; valueAddress < 0x00595400L && !monitor.isCancelled(); valueAddress += 4) {
            Address value = toAddr(valueAddress);
            long handler;
            long namePointer;
            try {
                handler = uint(memory.getInt(value.add(4)));
                namePointer = uint(memory.getInt(value.add(8)));
            }
            catch (Exception ignored) { continue; }
            if (handler < IMAGE_MIN || handler >= IMAGE_MAX || namePointer < 0x00556000L || namePointer >= 0x00582000L)
                continue;
            if (!isZeroDword(memory, value.add(12)) || !isZeroDword(memory, value.add(16))) continue;
            String text = readAscii(memory, namePointer, 100);
            if (text == null || !seen.add(valueAddress)) continue;
            long raw = uint(memory.getInt(value));
            rows.add(String.format("REG\t%08X\t%08X\t%08X\t%s",
                valueAddress, raw, handler, sanitize(text)));
        }
        out.println("REGISTRY_RECORDS\t" + rows.size());
        for (String row : rows) out.println(row);
    }

    private void dumpDeveloperActionTable(PrintWriter out) throws Exception {
        Memory memory = currentProgram.getMemory();
        out.println("ACTION_TABLE_DWORDS");
        for (long value = 0x0058A800L; value < 0x0058AA80L; value += 4) {
            Address address = toAddr(value);
            long dword = uint(memory.getInt(address));
            String target = describePointer(dword);
            int incomingCount = 0;
            ReferenceIterator incoming = currentProgram.getReferenceManager().getReferencesTo(address);
            while (incoming.hasNext()) { incoming.next(); incomingCount++; }
            if (dword != 0 || incomingCount != 0)
                out.println(String.format("DWORD\t%08X\t%08X\t%d\t%s", value, dword, incomingCount, target));
        }
    }

    private String describePointer(long value) {
        if (value < IMAGE_MIN || value >= IMAGE_MAX) return "";
        Address address = toAddr(value);
        Function function = currentProgram.getFunctionManager().getFunctionAt(address);
        if (function != null) return "FUNCTION " + function.getEntryPoint() + " " + function.getName();
        Data data = currentProgram.getListing().getDataAt(address);
        if (data != null) {
            try {
                String text = StringDataInstance.getStringDataInstance(data).getStringValue();
                if (text != null) return "STRING " + sanitize(text);
            }
            catch (Exception ignored) { }
        }
        return "ADDRESS " + address;
    }

    private static boolean isZeroDword(Memory memory, Address address) {
        try { return memory.getInt(address) == 0; }
        catch (Exception ignored) { return false; }
    }

    private String readAscii(Memory memory, long pointer, int maximum) {
        StringBuilder builder = new StringBuilder();
        try {
            for (int index = 0; index < maximum; ++index) {
                int value = memory.getByte(toAddr(pointer + index)) & 0xff;
                if (value == 0) return builder.length() >= 2 ? builder.toString() : null;
                if (value < 0x20 || value > 0x7e) return null;
                builder.append((char)value);
            }
        }
        catch (Exception ignored) { return null; }
        return null;
    }

    private static long uint(int value) { return value & 0xffffffffL; }

    private static String sanitize(String value) {
        return value.replace('\t', ' ').replace('\r', ' ').replace('\n', ' ');
    }
}
