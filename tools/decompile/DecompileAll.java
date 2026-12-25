// Ghidra headless postScript: writes every function's decompiled C, headed by its name and entry
// address, to the file named by the first script argument. Further arguments are entry addresses
// (hex) of code reached only through data, such as a handler table; each is disassembled and made
// a function first. For plain stripped ELFs such as mcu_util and mcu_util_485, after auto-analysis:
//   analyzeHeadless <proj_dir> <proj> -import <elf> -scriptPath tools/decompile \
//     -postScript DecompileAll.java <out.c> [0x<entry> ...]
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import java.io.PrintWriter;

public class DecompileAll extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        for (int i = 1; i < args.length; i++) {
            Address entry = toAddr(Long.decode(args[i]));
            disassemble(entry);
            if (getFunctionAt(entry) == null) createFunction(entry, null);
        }
        analyzeChanges(currentProgram);
        DecompInterface d = new DecompInterface();
        d.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[0])) {
            for (Function fn : currentProgram.getFunctionManager().getFunctions(true)) {
                DecompileResults r = d.decompileFunction(fn, 120, monitor);
                out.printf("// ==== %s @ %s%n", fn.getName(), fn.getEntryPoint());
                out.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// decompile failed: " + r.getErrorMessage());
            }
        }
    }
}
