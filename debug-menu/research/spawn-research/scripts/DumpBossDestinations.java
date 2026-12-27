// Dumps the retail destination records for the final Nepal boss sequence.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DumpBossDestinations extends GhidraScript {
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
        for (int i = 0; i < 0x67; ++i) {
            Address record = toAddr(Integer.toUnsignedLong(getInt(table.add(i * 4L))));
            String name = cString(toAddr(Integer.toUnsignedLong(getInt(record))));
            String path = cString(toAddr(Integer.toUnsignedLong(getInt(record.add(4)))));
            if (path.toLowerCase().contains("nepal/4_level") ||
                name.toLowerCase().contains("nepal/4_level")) {
                println(String.format(
                    "INDEX %d (0x%x) RECORD %s NAME %s PATH %s FIELDS %08X %08X %08X %08X %08X %08X",
                    i, i, record, name, path,
                    getInt(record), getInt(record.add(4)), getInt(record.add(8)),
                    getInt(record.add(12)), getInt(record.add(16)), getInt(record.add(20))));
            }
        }
    }
}
