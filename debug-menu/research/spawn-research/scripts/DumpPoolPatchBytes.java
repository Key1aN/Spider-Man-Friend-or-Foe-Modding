import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DumpPoolPatchBytes extends GhidraScript {
    private static final String[][] RANGES = {
        {"00452c58", "2"}, {"00452c64", "2"}, {"00457f95", "2"}, {"0045b6db", "2"},
        {"004db1ee", "5"}, {"004db208", "7"}, {"004db216", "3"}, {"004db21e", "2"},
        {"004db220", "6"}, {"004db25c", "3"}, {"004daa42", "2"}, {"00457908", "3"},
        {"0045ecf9", "7"}, {"0045ee26", "3"}
    };
    @Override protected void run() throws Exception {
        for (String[] range : RANGES) {
            Address address = toAddr(range[0]);
            int length = Integer.parseInt(range[1]);
            byte[] bytes = new byte[length];
            currentProgram.getMemory().getBytes(address, bytes);
            StringBuilder line = new StringBuilder(range[0] + ":");
            for (byte value : bytes) line.append(String.format(" %02X", value & 0xff));
            println(line.toString());
        }
    }
}
