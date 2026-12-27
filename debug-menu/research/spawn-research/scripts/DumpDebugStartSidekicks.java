import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DumpDebugStartSidekicks extends GhidraScript {
    private String cString(Address address) {
        StringBuilder out = new StringBuilder();
        try {
            for (int i = 0; i < 96; ++i) {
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
        Address ids = toAddr("0055afe8");
        Address names = toAddr("00583520");
        for (int i = 0; i < 13; ++i) {
            int id = getInt(ids.add(i * 4L));
            Address name = toAddr(Integer.toUnsignedLong(getInt(names.add(id * 16L))));
            println(String.format("OPTION %d ID %d NAME %s", i, id, cString(name)));
        }
    }
}
