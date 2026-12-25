// Ghidra headless postScript: seeds a function at every PyMethodDef entry from
// cython_tables.py, then writes one line per function with the module traceback
// names it references (prefix extras., or the optional third argument), its
// interned-name slots, and its callees.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Map;
import java.util.TreeMap;
import java.util.TreeSet;

public class CythonRefs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        String prefix = args.length > 2 ? args[2] : "extras.";
        Map<Address, String> slots = new TreeMap<>();
        for (String line : Files.readAllLines(Path.of(args[0]))) {
            String[] f = line.split(" ", 3);
            switch (f[0]) {
                case "slot" -> slots.put(toAddr(Long.decode(f[1])), f[2]);
                case "mdef" -> {
                    Address entry = toAddr(Long.decode(f[2].split(" ")[0]));
                    disassemble(entry);
                    if (getFunctionAt(entry) == null) createFunction(entry, null);
                }
                case "args" -> { } // attributed through the name slots each argument parser references
                default -> throw new IllegalArgumentException(line);
            }
        }
        analyzeChanges(currentProgram);
        try (PrintWriter out = new PrintWriter(args[1])) {
            for (Function fn : currentProgram.getFunctionManager().getFunctions(true)) {
                TreeSet<String> names = new TreeSet<>(), refs = new TreeSet<>(), calls = new TreeSet<>();
                for (Instruction ins : currentProgram.getListing().getInstructions(fn.getBody(), true)) {
                    for (Reference ref : ins.getReferencesFrom()) {
                        Address to = ref.getToAddress();
                        if (slots.containsKey(to)) refs.add(slots.get(to));
                        String s = cstring(to);
                        if (s.startsWith(prefix)) names.add(s);
                    }
                }
                for (Function callee : fn.getCalledFunctions(monitor)) calls.add(callee.getEntryPoint().toString());
                out.printf("func %s names=%s slots=%s calls=%s%n", fn.getEntryPoint(), names, refs, calls);
            }
        }
    }

    private String cstring(Address a) {
        StringBuilder sb = new StringBuilder();
        try {
            for (byte c; sb.length() < 160 && (c = getByte(a.add(sb.length()))) > 0; ) sb.append((char) c);
        } catch (Exception e) {
            return "";
        }
        return sb.toString();
    }
}
