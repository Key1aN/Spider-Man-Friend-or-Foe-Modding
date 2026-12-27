// Prints focused instruction ranges needed to recover V10 custom conventions.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class PrintSpawnAssembly extends GhidraScript {
    private void printRange(String startText, String endText) throws Exception {
        Address start = toAddr(startText);
        Address end = toAddr(endText);
        println("\n===== " + start + " .. " + end + " =====");
        InstructionIterator iterator = currentProgram.getListing().getInstructions(start, true);
        while (iterator.hasNext()) {
            Instruction instruction = iterator.next();
            if (instruction.getAddress().compareTo(end) > 0) break;
            println(instruction.getAddress() + "  " + instruction);
        }
    }

    @Override
    protected void run() throws Exception {
        printRange("0045cb09", "0045cbe1");
        printRange("004520d8", "00452140");
        printRange("004573f0", "004574a0");
        printRange("004578b0", "00457940");
        printRange("0045ed91", "0045ee68");
        printRange("00452c20", "00452cc0");
        printRange("004538c0", "00453920");
        printRange("004db1d0", "004db280");
        printRange("004daa3d", "004daa80");
        printRange("004dae10", "004db050");
        printRange("0045af5d", "0045afd0");
        printRange("0045cf50", "0045cf90");
        printRange("0045bb8d", "0045bbd5");
        printRange("004f1230", "004f12b5");
        printRange("00500f03", "00501170");
        printRange("0045875f", "00458890");
    }
}
