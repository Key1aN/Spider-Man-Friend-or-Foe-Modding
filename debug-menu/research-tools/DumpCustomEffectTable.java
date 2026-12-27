// Dumps the retail CustomEffects registry, optionally filtered by path text.
// Usage: -postScript DumpCustomEffectTable.java Mysterio
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;

public class DumpCustomEffectTable extends GhidraScript {
    @Override
    public void run() throws Exception {
        String filter = getScriptArgs().length == 0 ? "" : getScriptArgs()[0].toLowerCase();
        Address cursor = toAddr(0x00584bd0L);
        Address end = toAddr(0x00586474L);
        int index = 0;
        while (cursor.compareTo(end) < 0 && !monitor.isCancelled()) {
            int effectKind = getInt(cursor);
            int variant = getInt(cursor.add(4));
            long pathPointer = Integer.toUnsignedLong(getInt(cursor.add(8)));
            int implementationKind = getInt(cursor.add(12));
            Address pathAddress = toAddr(pathPointer);
            String path = readString(pathAddress);
            if (path != null && path.toLowerCase().contains(filter)) {
                println(String.format(
                    "index=%d row=%s effectKind=0x%08x variant=0x%08x path=%s implementationKind=0x%08x",
                    index, cursor, effectKind, variant, path, implementationKind));
            }
            cursor = cursor.add(16);
            ++index;
        }
    }

    private String readString(Address address) {
        Data data = getDataAt(address);
        if (data == null) return null;
        try {
            return StringDataInstance.getStringDataInstance(data).getStringValue();
        } catch (Exception ignored) {
            return null;
        }
    }
}
