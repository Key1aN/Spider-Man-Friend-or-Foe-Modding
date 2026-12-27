// Finds exact/substring string matches and prints first- and second-level references.
// Usage: -postScript FindStringReferences.java "CustomEffects/Mysterio/Appear"
import ghidra.app.script.GhidraScript;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class FindStringReferences extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] needles = getScriptArgs();
        DataIterator data = currentProgram.getListing().getDefinedData(true);
        while (data.hasNext() && !monitor.isCancelled()) {
            Data item = data.next();
            String value;
            try { value = StringDataInstance.getStringDataInstance(item).getStringValue(); }
            catch (Exception ignored) { continue; }
            if (value == null || !matches(value, needles)) continue;
            println("STRING " + item.getAddress() + " " + value);
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(item.getAddress());
            while (refs.hasNext()) {
                Reference ref = refs.next();
                printReference("  XREF", ref);
                if (getFunctionContaining(ref.getFromAddress()) == null) {
                    ReferenceIterator indirect = currentProgram.getReferenceManager().getReferencesTo(ref.getFromAddress());
                    while (indirect.hasNext()) printReference("    XREF2", indirect.next());
                }
            }
        }
    }

    private boolean matches(String value, String[] needles) {
        String lower = value.toLowerCase();
        for (String needle : needles) if (lower.contains(needle.toLowerCase())) return true;
        return false;
    }

    private void printReference(String prefix, Reference ref) {
        Function owner = getFunctionContaining(ref.getFromAddress());
        println(prefix + " " + ref.getFromAddress() + " " + ref.getReferenceType() + " owner=" +
            (owner == null ? "null" : owner.getName() + "@" + owner.getEntryPoint()));
    }
}
