// Dumps the static level records surrounding the shipped Playground strings.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.Memory;

public class DumpPlaygroundTables extends GhidraScript {
    private String asciiAt(long value) {
        if (value < 0x00400000L || value > 0x00600000L) return "";
        try {
            Address address = toAddr(value);
            StringBuilder text = new StringBuilder();
            for (int i = 0; i < 96; ++i) {
                int c = currentProgram.getMemory().getByte(address.add(i)) & 0xff;
                if (c == 0) return text.length() >= 3 ? text.toString() : "";
                if (c < 0x20 || c > 0x7e) return "";
                text.append((char)c);
            }
        } catch (Exception ignored) { }
        return "";
    }

    @Override
    protected void run() throws Exception {
        Memory memory = currentProgram.getMemory();
        Address cursor = toAddr("00584600");
        Address end = toAddr("00584a00");
        while (cursor.compareTo(end) < 0) {
            long value = memory.getInt(cursor) & 0xffffffffL;
            String text = asciiAt(value);
            println(cursor + " = 0x" + Long.toHexString(value) + (text.isEmpty() ? "" : " -> \"" + text + "\""));
            cursor = cursor.add(4);
        }
    }
}
