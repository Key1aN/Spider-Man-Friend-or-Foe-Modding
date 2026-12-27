// Ghidra headless post-script: locate selected debug/gameplay strings, walk
// direct data/code references, and decompile every containing function found.

import java.util.ArrayDeque;
import java.util.LinkedHashMap;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Queue;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.ReferenceManager;

public class AnalyzeDebugFeatures extends GhidraScript {
    private static final String[] PATTERNS = {
        "Kill everyone inside trigger volume",
        "Move to next trigger volume",
        "SkipBoss",
        "TestNis",
        "LoadNextBossLevel",
        "LoadNextSidekickMeetingLevel",
        "LoadNextLevel",
        "TransitionGameplayToNextLevel",
        "PendingLevelExit",
        "BossBattleDefeated",
        "boss_done",
        "SKIP",
        "Encounters"
    };

    private static final class SearchNode {
        final Address address;
        final int depth;
        SearchNode(Address address, int depth) {
            this.address = address;
            this.depth = depth;
        }
    }

    @Override
    public void run() throws Exception {
        Listing listing = currentProgram.getListing();
        ReferenceManager references = currentProgram.getReferenceManager();
        FunctionManager functions = currentProgram.getFunctionManager();
        Map<Address, Function> foundFunctions = new LinkedHashMap<>();

        DataIterator iterator = listing.getDefinedData(true);
        while (iterator.hasNext() && !monitor.isCancelled()) {
            Data data = iterator.next();
            String value;
            try {
                value = StringDataInstance.getStringDataInstance(data).getStringValue();
            }
            catch (Exception ignored) {
                continue;
            }
            if (value == null || !matches(value)) {
                continue;
            }
            Address address = data.getAddress();
            println("STRING " + address + " " + value);
            Queue<SearchNode> frontier = new ArrayDeque<>();
            Set<Address> visited = new HashSet<>();
            frontier.add(new SearchNode(address, 0));
            while (!frontier.isEmpty()) {
                SearchNode node = frontier.remove();
                if (node.depth > 2 || !visited.add(node.address)) {
                    continue;
                }
                ReferenceIterator incoming = references.getReferencesTo(node.address);
                while (incoming.hasNext()) {
                    Reference reference = incoming.next();
                    Address source = reference.getFromAddress();
                    println("  REF depth=" + node.depth + " " + source + " -> " +
                        node.address + " type=" + reference.getReferenceType());
                    Function function = functions.getFunctionContaining(source);
                    if (function != null) {
                        foundFunctions.put(function.getEntryPoint(), function);
                    }
                    else {
                        frontier.add(new SearchNode(source, node.depth + 1));
                    }
                }
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (Map.Entry<Address, Function> entry : foundFunctions.entrySet()) {
            Function function = entry.getValue();
            println("\nFUNCTION " + function.getEntryPoint() + " " + function.getName());
            DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
            if (result.decompileCompleted()) {
                println(result.getDecompiledFunction().getC());
            }
            else {
                println("DECOMPILE FAILED: " + result.getErrorMessage());
            }
        }
        decompiler.dispose();
    }

    private static boolean matches(String value) {
        String lower = value.toLowerCase(Locale.ROOT);
        for (String pattern : PATTERNS) {
            if (lower.contains(pattern.toLowerCase(Locale.ROOT))) {
                return true;
            }
        }
        return false;
    }
}
