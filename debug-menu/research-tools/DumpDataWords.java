// Dumps 32-bit words from a data range with pointer/string/function hints.
// Usage: -postScript DumpDataWords.java 00585000 128
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;

public class DumpDataWords extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address cursor = toAddr(Long.parseUnsignedLong(args[0].replace("0x", ""), 16));
        int count = Integer.parseInt(args[1]);
        for (int index = 0; index < count; ++index, cursor = cursor.add(4)) {
            int raw = getInt(cursor);
            Address target = toAddr(Integer.toUnsignedLong(raw));
            Function function = getFunctionAt(target);
            String hint = "";
            if (function != null) hint = " function=" + function.getName();
            else {
                Data data = getDataAt(target);
                if (data != null) {
                    try {
                        String value = StringDataInstance.getStringDataInstance(data).getStringValue();
                        if (value != null) hint = " string=" + value;
                    } catch (Exception ignored) {}
                }
            }
            println(cursor + " 0x" + String.format("%08x", raw) + hint);
        }
    }
}
