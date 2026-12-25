// Ghidra script for a Cython 0.29 module, run after the analysis: makes a function at each method that cython_tables.py
// lists, names strings, constants, cached builtins and Cython's helpers, then writes one pseudo-C file per Python
// method, each function headed by the Python lines its error branches report. The decompiler can drop PyTuple_Pack's
// arguments: the count is right.
// Arguments: <cython_tables output> <output dir> <module, e.g. extras.serial_485_wrapper> [retry seconds]
// A function fails after 120 s or at Ghidra's payload limit ("Response buffer size exceeded"). With [retry seconds] it
// is tried again with that time and 1024 MB, which can need GHIDRA_HEADLESS_MAXMEM=8G. One that still fails is written
// as DECOMPILE FAILED.
import ghidra.app.cmd.function.ApplyFunctionSignatureCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.CharDataType;
import ghidra.program.model.data.DataType;
import ghidra.program.model.data.DoubleDataType;
import ghidra.program.model.data.FunctionDefinitionDataType;
import ghidra.program.model.data.IntegerDataType;
import ghidra.program.model.data.ParameterDefinition;
import ghidra.program.model.data.ParameterDefinitionImpl;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.data.VoidDataType;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.pcode.PcodeOpAST;
import ghidra.program.model.pcode.Varnode;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.SourceType;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class CythonDecompile extends GhidraScript {
    // sig: return type, then parameters (v void, p object, i int, s char *, d double). A helper matches on its named callees, a
    // string, or its exact mnemonics. PyInt_AddObjC and PyInt_AndObjC have two rules each, because Ghidra gives their shared
    // block to either one. ContainsIn is GCC's clone of Contains with `in` folded in.
    record Helper(String name, String sig, String callees, String string, String mnemonics) {}

    static final Helper[] HELPERS = {
        new Helper("Py_INCREF", "vp", "", null, "ldr add str bx"),
        new Helper("Py_DECREF", "vp", "_Py_Dealloc", null, null),
        new Helper("Py_XDECREF", "vp", "Py_DECREF", null, "cmp bxeq b"),
        new Helper("Py_XINCREF", "vp", "Py_INCREF", null, "cmp bxeq b"),
        new Helper("eq", "ipp", "", null, "sub clz mov bx"),
        new Helper("HasFeature", "iii", "", null, "tst movne moveq bx"),
        new Helper("AddTraceback", "vsiis", "PyFrame_New,PyTraceBack_Here,Py_XDECREF,_PyThreadState_UncheckedGet", null, null),
        new Helper("GetAttrStr", "ppp", "PyObject_GetAttr", null, null),
        new Helper("SetAttrStr", "ippp", "PyObject_SetAttr", null, null),
        new Helper("PyObject_Call", "pppp", "PyErr_Occurred,PyErr_SetString,PyObject_Call,Py_EnterRecursiveCall,Py_LeaveRecursiveCall", null, null),
        new Helper("CallMethO", "ppp", "PyErr_Occurred,PyErr_SetString,Py_EnterRecursiveCall,Py_LeaveRecursiveCall", null, null),
        new Helper("RaiseArgtupleInvalid", "vsiiii", null, "positional argument%.1s", null),
        new Helper("ParseOptionalKeywords", "ipppis", null, "got an unexpected keyword argument", null),
        new Helper("GetBuiltinName", "pp", null, "is not defined", null),
        new Helper("GetModuleGlobalName", "pppp", "GetBuiltinName,PyErr_Occurred,Py_INCREF,_PyDict_GetItem_KnownHash", null, null),
        new Helper("PyFunction_FastCall", "pppi", "PyEval_EvalCodeEx,Py_EnterRecursiveCall,Py_LeaveRecursiveCall,Py_XDECREF", null, null),
        new Helper("IsTrue", "ip", "PyObject_IsTrue", null, null),
        new Helper("Contains", "ippi", "PySequence_Contains", null, "cpy cpy stmdb cpy cpy bl cmp ldmialt sub clz mov sub clz mov ldmia"),
        new Helper("ContainsIn", "ipp", "PySequence_Contains", null, "cpy cpy stmdb cpy bl cmp subge clzge movge ldmia"),
        new Helper("GetItem", "ppp", null, "object is not subscriptable", null),
        new Helper("LookupSpecial", "ppp", "PyErr_SetObject,Py_INCREF,_PyType_Lookup", null, null),
        new Helper("RaiseTooManyValuesError", "vi", null, "too many values to unpack", null),
        new Helper("Raise", "vpppp", null, "should have returned an instance of BaseException", null),
        new Helper("ErrFetch", "vpppp", "", null, "ldr str ldr str ldr str mov str str str bx"),
        new Helper("ErrRestore", "vpppp", "Py_XDECREF", null, "ldr stmdb ldr ldr str strd cpy bl cpy bl cpy ldmia b"),
        new Helper("ExceptionReset", "vpppp", "Py_XDECREF", null, "ldr stmdb ldr ldr stmia cpy bl cpy bl cpy ldmia b"),
        new Helper("GetException", "ipppp", "PyErr_NormalizeException,PyException_SetTraceback,Py_XDECREF,Py_XINCREF", null, null),
        new Helper("PyFloat_AddObjC", "pppd", "PyErr_Occurred,PyFloat_FromDouble,PyLong_AsDouble,PyNumber_Add,eq", null, null),
        new Helper("PyInt_SubtractObjC", "pppi", "PyFloat_FromDouble,PyLong_FromLong,PyLong_FromLongLong,PyNumber_InPlaceSubtract,eq", null, null),
        new Helper("PyCFunction_FastCall", "pppi", "", null, "ldr str ldr ldr tst movne ldreq tst beq cpy mov ldr bx cpy ldr bx"),
        new Helper("CallOneArg", "ppp", "CallMethO,PyCFunction_FastCall,PyFunction_FastCall,PyType_IsSubtype,eq", null, null),
        new Helper("CallNoArg", "pp", "CallMethO,PyFunction_FastCall,PyObject_Call,PyType_IsSubtype,eq", null, null),
        new Helper("Call2Args", "pppp", "PyCFunction_FastCall,PyFunction_FastCall,PyObject_Call,PyTuple_New,PyType_IsSubtype,Py_DECREF,Py_INCREF,eq", null, null),
        new Helper("CallMethod1", "pppp", "Call2Args,Py_DECREF", null, null),
        new Helper("PopIndex", "ppp", "CallMethod1", null, "ldr cpy add ldr b"),
        new Helper("ExceptionSave", "vpppp", "Py_XINCREF", null, "stmdb cpy ldr cpy bl ldr str ldr str ldr str ldr bl ldr bl ldr ldmia b"),
        new Helper("GivenExceptionMatches", "ipp", "HasFeature,PyErr_GivenExceptionMatches", null, null),
        new Helper("ExceptionMatches", "ipp", "GivenExceptionMatches,HasFeature", null, null),
        new Helper("RaiseNeedMoreValuesError", "vi", null, "need more than %zd value", null),
        new Helper("IterFinish", "i", "GivenExceptionMatches,Py_DECREF,Py_XDECREF,_PyThreadState_UncheckedGet", null, null),
        new Helper("IternextUnpackEndCheck", "ipi", "IterFinish,Py_DECREF,RaiseTooManyValuesError", null, null),
        new Helper("Pyx_PyDict_GetItem", "ppp", "HasFeature,PyDict_GetItemWithError,PyErr_Occurred,PyErr_SetObject,PyTuple_Pack,Py_DECREF,Py_INCREF", null, null),
        new Helper("PyUnicode_Equals", "ippi", "IsTrue,PyObject_RichCompare,Py_DECREF,_PyUnicode_Ready,eq,memcmp", null, null),
        new Helper("GetItemInt_Fast", "ppii", "PyErr_Clear,PyErr_ExceptionMatches,PyLong_FromSsize_t,Py_INCREF,eq", null, "stmdb cpy ldr cpy ldr cpy add ldr ldr cpy str cpy bl cmp beq ldr eor cmp orrge tst addeq cpyne cpy bl cmp ldrne ldrne bne cpy bl cpy cpy add ldmia b ldr cpy ldr str cpy bl cmp beq ldr eor cmp orrge tst addeq cpyne cpy bl cmp beq add ldr cpy bl cpy add ldmia ldr cmp beq ldr cmp beq ands beq ldr cmp beq cpy blx cmp addge bge ldr ldr ldr bl cmp beq bl ldr cpy cpy add ldmia bx cpy b"),
        new Helper("GetItemInt_Fast", "ppi", "PyErr_Clear,PyErr_ExceptionMatches,PyLong_FromSsize_t,Py_INCREF,eq", null, "stmdb cpy ldr cpy ldr add ldr ldr cpy str cpy bl cmp beq ldr cmp cpyge addlt cpy bl cmp ldrne ldrne bne cpy bl cpy cpy add ldmia b ldr cpy ldr str cpy bl cmp beq ldr cmp cpyge addlt cpy bl cmp beq add ldr cpy bl cpy add ldmia ldr cmp beq ldr cmp beq cmp bge ldr cmp beq cpy blx cmp addge bge ldr ldr ldr bl cmp beq bl ldr cpy cpy add ldmia bx cpy b"),
        new Helper("PyInt_AddObjC", "pppii", "PyFloat_FromDouble,PyLong_FromLong,PyNumber_InPlaceAdd,eq", null, null),
        new Helper("PyInt_AddObjC", "pppii", "PyFloat_FromDouble,PyLong_FromLong,PyLong_FromLongLong,PyNumber_InPlaceAdd,eq", null, null),
        new Helper("PyInt_EqObjC", "pppi", "PyObject_RichCompare,Py_INCREF,eq", null, "stmdb cmp ldr add bne ldr ldr str cpy bl ldr add ldmia ldr cpy ldr cpy ldr cpy cpy str cpy bl cmp beq ldr cmp bne cmp bne b cmn bne cmp rsblt movlt blt ldr b cmp ble cmp bne ldrh cmp b ldr cpy ldr str cpy bl cmp beq vmov vldr.64 vcvt.f64.s32 vcmp.f64 vmrs beq b mov cpy cpy add ldmia b"),
        new Helper("RaiseClosureNameError", "vs", null, "referenced before assignment in enclosing scope", null),
        new Helper("PyInt_SubtractObjC", "pppii", "PyFloat_FromDouble,PyLong_FromLong,PyNumber_InPlaceSubtract,eq", null, null),
        new Helper("Pyx_PyUnicode_Join", "ppiii", null, "join() result is too long for a Python string", null),
        new Helper("PyObject_GetSlice", "ppiippii", null, "object is unsliceable", "stmdb cpy ldr ldr ldr add ldr cmp ldr beq cpy ldr cmp beq cmp cpy ldrne bne cmp ldrne cpyne bne ldr cmp beq cpy bl subs cpyne bne mov b ldr ldr cmp ldrne movne bne ldr cmp beq cpy bl subs cpyne bne cpy bl cpy add ldmia ldr ldr ldr cpy cpy ldr str cpy bl cpy cpy bl cpy bl cmp beq ldr cpy cpy blx cmp cpy bne cpy bl b ldr ldr ldr add ldr ldr bl b"),
        new Helper("PyObject_GetSlice", "ppp", null, "object is unsliceable", "ldr stmdb ldr ldr cmp add beq ldr cmp beq cpy mov cpy bl subs bne mov b ldr ldr ldr str cpy bl cpy cpy bl mov bl cmp beq ldr cpy cpy blx cpy cpy bl cpy add ldmia ldr ldr ldr add ldr ldr bl b"),
        new Helper("PyObject_Append", "ipp", "CallMethod1,Py_DECREF,Pyx_PyList_Append,eq", null, null),
        new Helper("PyInt_AndObjC", "pppii", "PyLong_FromLong,PyNumber_InPlaceAnd,eq", null, null),
        new Helper("PyInt_AndObjC", "pppii", "PyLong_FromLong,PyLong_FromLongLong,PyNumber_InPlaceAnd,eq", null, null),
        new Helper("PyInt_NeObjC", "pppi", "PyObject_RichCompare,Py_INCREF,eq", null, "stmdb cmp ldr add bne ldr ldr str cpy bl ldr add ldmia ldr cpy ldr cpy ldr cpy str cpy bl cmp beq ldr cmp bne cmp beq ldr b cmp bne ldrh cmp b ldr cpy ldr str cpy bl cmp beq vmov vldr.64 vcvt.f64.s32 vcmp.f64 vmrs bne b mov cpy cpy add ldmia b"),
        new Helper("ListComp_Append", "ipp", "Py_INCREF", null, "stmdb ldr ldr cmp bgt ldmia b cpy cpy cpy bl ldr add str add bl mov ldmia"),
        new Helper("PyFloat_AddObjC", "pppdi", "PyErr_Occurred,PyFloat_FromDouble,PyLong_AsDouble,PyNumber_Add,PyNumber_InPlaceAdd,eq", null, null),
        new Helper("CyFunction_New", "ppipppp", "PyObject_GC_Track,_PyObject_GC_New", null, "stmdb cpy ldr sub cpy cpy add cpy ldr bl ldr cpy str cpy str ldr str cpy bl subs beq bl cpy add ldmia"),
        new Helper("Generator_New", "ppppppp", "PyObject_GC_Track,Py_XINCREF,_PyObject_GC_New", null, "stmdb cpy ldr mov str cpy str cpy ldr bl strb cpy str str str str str str str str bl str cpy bl str cpy bl str cpy bl str cpy bl cpy ldmia stmdb cpy ldr cpy ldr cpy bl cmp ldmiaeq str cpy str cpy cpy ldmia b"),
        new Helper("Coroutine_ExceptionClear", "vp", "Py_XDECREF", null, "cpy mov stmdb ldmia ldr str str str bl cpy bl cpy ldmia b"),
        new Helper("Coroutine_clear", "ip", "Coroutine_ExceptionClear,Py_DECREF", null, null),
        new Helper("GetItemInt_List_Fast", "ppii", "PyLong_FromSsize_t,PyObject_GetItem,Py_DECREF,Py_INCREF", null, "stmdb subs beq bl cpy cpy cpy bl cpy ldmia stmdb cpy ldr cpy ands addne cpyeq cpy bl cmp bne cpy bl cpy cpy ldmia b ldr ldr cpy bl ldmia"),
        new Helper("Pyx_PyList_Append", "ipp", "PyList_Append,Py_INCREF", null, "adr add ldr ldr stmdb ldr mov cmp movle movgt cmp movge cmp bne ldmia b cpy cpy cpy bl ldr add str add bl mov ldmia"),
        new Helper("copy_spec_to_module", "ippssi", "PyDict_SetItemString,PyErr_Clear,PyErr_ExceptionMatches,PyObject_GetAttrString,Py_DECREF", null, null),
        new Helper("PyUnicode_From_int", "piiii", "PyUnicode_FromOrdinal", "00010203040506070809", null),
        new Helper("dict_iter_next", "ipippi", null, "dictionary changed size during iteration", null),
        new Helper("PyDict_ContainsTF", "ippi", "PyDict_Contains", null, "cpy cpy stmdb cpy cpy bl cmp ldmialt sub clz mov sub clz mov ldmia"),
        // klipper/toolchain/cython_build.sh's gcc schedules these apart from stock's: the same code in another order.
        new Helper("PyCFunction_FastCall", "pppi", "", null, "ldr str ldr ldr tst ldreq movne tst beq cpy mov ldr bx cpy ldr bx"),
        new Helper("PyObject_GetSlice", "ppiippii", null, "object is unsliceable", "stmdb cpy ldr ldr ldr ldr add ldr cmp beq cpy ldr cmp beq cmp cpy ldrne bne cmp ldrne cpyne bne ldr cmp beq cpy bl subs cpyne bne mov b ldr ldr cmp ldrne movne bne ldr cmp beq cpy bl subs cpyne bne cpy bl cpy add ldmia ldr ldr ldr cpy cpy ldr cpy str bl cpy cpy bl cpy bl cmp beq ldr cpy cpy blx cmp cpy bne cpy bl b ldr ldr ldr add ldr ldr bl b"),
        new Helper("Generator_New", "ppppppp", "PyObject_GC_Track,Py_XINCREF,_PyObject_GC_New", null, "stmdb cpy ldr mov str cpy str cpy ldr bl cpy strb str str str str str str str str bl cpy str bl cpy str bl cpy str bl cpy str bl cpy ldmia stmdb cpy cpy cpy ldr ldr bl cmp ldmiaeq str cpy str cpy cpy ldmia b"),
        // Ghidra folds GetItemInt_Generic, reached only by a tail branch, into our GetItemInt_Fast.
        new Helper("GetItemInt_Fast", "ppi", "PyErr_Clear,PyErr_ExceptionMatches,PyLong_FromSsize_t,PyObject_GetItem,Py_DECREF,Py_INCREF,eq", null, "stmdb subs beq bl cpy cpy bl cpy cpy ldmia stmdb cpy ldr cpy ldr add ldr ldr cpy cpy str bl cmp beq ldr cmp addlt cpyge cpy bl cmp ldrne ldrne bne cpy bl cpy cpy add ldmia b ldr cpy ldr cpy str bl cmp beq ldr cmp addlt cpyge cpy bl cmp beq add ldr cpy bl cpy add ldmia ldr cmp beq ldr cmp beq cmp bge ldr cmp beq cpy blx cmp addge bge ldr ldr ldr bl cmp beq bl ldr cpy cpy add ldmia bx cpy b"),
        new Helper("PyObject_GetSlice", "ppp", null, "object is unsliceable", "ldr stmdb ldr ldr cmp add beq ldr cmp beq cpy mov cpy bl subs bne mov b ldr ldr ldr cpy str bl cpy cpy bl mov bl cmp beq ldr cpy cpy blx cpy cpy bl cpy add ldmia ldr ldr ldr add ldr ldr bl b"),
    };

    private DecompInterface dec, retry;
    private int retrySeconds;
    private final Set<Address> retried = new HashSet<>();
    private Function traceback;
    private final Map<String, String> legend = new TreeMap<>();

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        String module = args[2];
        Set<String> used = new HashSet<>();
        Set<Address> pw = new HashSet<>();
        for (String line : Files.readAllLines(Path.of(args[0]))) {
            String[] f = line.split(" ", 3);
            if (f[0].equals("slot")) {
                String label = slotLabel(f[2], used);
                createLabel(toAddr(Long.decode(f[1])), label, true, SourceType.USER_DEFINED);
                legend.put(label, f[2]);
            } else if (f[0].equals("mdef")) {
                Address entry = toAddr(Long.decode(f[2].split(" ")[0]));
                seed(entry);
                pw.add(entry);
            }
        }
        Function init = getGlobalFunctions("PyInit_" + module.substring(module.lastIndexOf('.') + 1)).get(0);
        Address moduledef = null;
        for (Instruction ins : currentProgram.getListing().getInstructions(init.getBody(), true))
            for (Reference ref : ins.getReferencesFrom())
                if (currentProgram.getMemory().getBlock(ref.getToAddress()).getName().equals(".data")) moduledef = ref.getToAddress();
        List<Function> moduleFns = new ArrayList<>();
        for (Address slot = toAddr(getInt(moduledef.add(0x24))); getInt(slot) != 0; slot = slot.add(8)) {
            Address entry = toAddr(getInt(slot.add(4)));
            seed(entry);
            getFunctionAt(entry).setName(getInt(slot) == 1 ? "module_create" : "module_exec", SourceType.USER_DEFINED);
            moduleFns.add(getFunctionAt(entry));
        }
        analyzeChanges(currentProgram);
        for (Function fn : currentProgram.getFunctionManager().getFunctions(true))
            if (fn.getName().equals("PyFloat_FromDouble"))
                new ApplyFunctionSignatureCmd(fn.getEntryPoint(), signature(new Helper("PyFloat_FromDouble", "pd", null, null, null)),
                        SourceType.USER_DEFINED).applyTo(currentProgram);

        dec = decompiler(0);
        if (args.length > 3) {
            retry = decompiler(1024);
            retrySeconds = Integer.parseInt(args[3]);
        }

        Map<String, List<Function>> byMethod = new TreeMap<>();
        for (Function fn : currentProgram.getFunctionManager().getFunctions(true)) {
            TreeSet<String> names = new TreeSet<>();
            for (String s : strings(fn))
                if (s.startsWith(module + ".")) names.add(s.substring(module.length() + 1));
            if (names.size() != 1 || names.first().startsWith("__pyx_scope_struct")) continue;
            List<Function> fns = byMethod.computeIfAbsent(names.first(), k -> new ArrayList<>());
            fns.add(pw.contains(fn.getEntryPoint()) ? 0 : fns.size(), fn);
        }
        // A generator body reports its traceback as plain "genexpr"; it is found as the code
        // pointer its genexpr constructor passes to the generator factory.
        MemoryBlock text = currentProgram.getMemory().getBlock(".text");
        for (Map.Entry<String, List<Function>> e : byMethod.entrySet()) {
            if (!e.getKey().endsWith(".genexpr")) continue;
            for (Function fn : List.copyOf(e.getValue())) {
                DecompileResults res = decompile(fn);
                if (!res.decompileCompleted()) continue;
                for (Iterator<PcodeOpAST> it = res.getHighFunction().getPcodeOps(); it.hasNext(); ) {
                    PcodeOpAST op = it.next();
                    for (int i = 1; op.getOpcode() == PcodeOp.CALL && i < op.getNumInputs(); i++) {
                        Address body = toAddr(op.getInput(i).getOffset());
                        if (!op.getInput(i).isConstant() || !text.contains(body)) continue;
                        seed(body);
                        if (!e.getValue().contains(getFunctionAt(body))) e.getValue().add(getFunctionAt(body));
                    }
                }
            }
        }
        for (Map.Entry<String, List<Function>> e : byMethod.entrySet()) {
            String base = e.getKey().replace('.', '_');
            int body = 0;
            for (Function fn : e.getValue())
                fn.setName(pw.contains(fn.getEntryPoint()) && e.getValue().size() > 1 ? "pw_" + base
                        : base + (body++ == 0 ? "" : "_" + body), SourceType.USER_DEFINED);
        }

        StringBuilder helperLog = new StringBuilder();
        for (boolean changed = true; changed; ) {
            changed = false;
            for (Function fn : currentProgram.getFunctionManager().getFunctions(true)) {
                if (!fn.getName().startsWith("FUN_")) continue;
                for (Helper h : HELPERS)
                    if (matches(h, fn)) {
                        fn.setName(h.name(), SourceType.USER_DEFINED);
                        new ApplyFunctionSignatureCmd(fn.getEntryPoint(), signature(h), SourceType.USER_DEFINED).applyTo(currentProgram);
                        helperLog.append(String.format("%s %s%n", fn.getEntryPoint(), h.name()));
                        if (h.name().equals("AddTraceback")) traceback = fn;
                        changed = true;
                        break;
                    }
            }
        }

        for (Function exec : List.copyOf(moduleFns)) {
            Map<Address, Function> callees = new TreeMap<>();
            for (Function fn : exec.getCalledFunctions(monitor)) callees.put(fn.getEntryPoint(), fn);
            for (Function fn : callees.values())
                if (fn.getName().startsWith("FUN_") || fn.getName().equals("entry")) moduleFns.add(fn);
        }
        Pattern constant = Pattern.compile("DAT_(\\p{XDigit}{8}) = (?:\\(void \\*\\))?(PyLong_FromLong|PyFloat_FromDouble|PyTuple_Pack|GetBuiltinName)\\(\\s*([^()]*?)\\s*\\)");
        for (Function fn : moduleFns) {
            DecompileResults res = decompile(fn);
            if (!res.decompileCompleted()) continue;
            Matcher m = constant.matcher(res.getDecompiledFunction().getC());
            while (m.find()) {
                String label = switch (m.group(2)) {
                    case "PyLong_FromLong" -> "int_" + String.valueOf(Long.decode(m.group(3)).intValue()).replace('-', 'm');
                    case "PyFloat_FromDouble" -> "float_" + m.group(3).replaceAll("[^A-Za-z0-9]", "_");
                    case "GetBuiltinName" -> "builtin_" + m.group(3).substring(2);
                    default -> "tuple_" + m.group(1);
                };
                createLabel(toAddr(Long.parseLong(m.group(1), 16)), label, true, SourceType.USER_DEFINED);
                legend.put(label, m.group(2) + "(" + m.group(3) + ")");
            }
        }

        try (PrintWriter out = new PrintWriter(Path.of(args[1], "_helpers.txt").toFile())) {
            out.print(helperLog);
        }
        write(args[1], "_module", moduleFns);
        for (Map.Entry<String, List<Function>> e : byMethod.entrySet()) write(args[1], e.getKey(), e.getValue());
    }

    private DecompInterface decompiler(int payloadMBytes) {
        DecompileOptions options = new DecompileOptions();
        options.grabFromProgram(currentProgram);
        options.setRespectReadOnly(true);
        // Cython c_line constants would otherwise print as pointers into the ELF tables.
        options.setInferConstantPointers(false);
        if (payloadMBytes > 0) options.setMaxPayloadMBytes(payloadMBytes);
        DecompInterface d = new DecompInterface();
        d.setOptions(options);
        d.openProgram(currentProgram);
        return d;
    }

    private DecompileResults decompile(Function fn) {
        if (retried.contains(fn.getEntryPoint())) return retry.decompileFunction(fn, retrySeconds, monitor);
        DecompileResults res = dec.decompileFunction(fn, 120, monitor);
        if (res.decompileCompleted() || retry == null) return res;
        retried.add(fn.getEntryPoint());
        println(String.format("retry %s @ %s: %s", fn.getName(), fn.getEntryPoint(), res.getErrorMessage()));
        return retry.decompileFunction(fn, retrySeconds, monitor);
    }

    private void seed(Address entry) {
        disassemble(entry);
        if (getFunctionAt(entry) == null) createFunction(entry, null);
    }

    private boolean matches(Helper h, Function fn) {
        if (h.callees() != null) {
            TreeSet<String> named = new TreeSet<>();
            for (Function c : fn.getCalledFunctions(monitor))
                if (!c.getName().startsWith("FUN_")) named.add(c.getName());
            if (!named.equals(new TreeSet<>(h.callees().isEmpty() ? List.of() : Arrays.asList(h.callees().split(","))))) return false;
        }
        if (h.string() != null && strings(fn).stream().noneMatch(s -> s.contains(h.string()))) return false;
        if (h.mnemonics() != null) {
            StringBuilder sb = new StringBuilder();
            for (Instruction ins : currentProgram.getListing().getInstructions(fn.getBody(), true))
                sb.append(sb.length() == 0 ? "" : " ").append(ins.getMnemonicString());
            if (!sb.toString().equals(h.mnemonics())) return false;
        }
        return true;
    }

    private FunctionDefinitionDataType signature(Helper h) {
        FunctionDefinitionDataType def = new FunctionDefinitionDataType(h.name());
        def.setReturnType(type(h.sig().charAt(0)));
        ParameterDefinition[] params = new ParameterDefinition[h.sig().length() - 1];
        for (int i = 0; i < params.length; i++) params[i] = new ParameterDefinitionImpl("a" + i, type(h.sig().charAt(i + 1)), null);
        def.setArguments(params);
        return def;
    }

    private DataType type(char c) {
        return switch (c) {
            case 'v' -> VoidDataType.dataType;
            case 'i' -> IntegerDataType.dataType;
            case 's' -> new PointerDataType(CharDataType.dataType);
            case 'd' -> DoubleDataType.dataType;
            default -> new PointerDataType(VoidDataType.dataType);
        };
    }

    private void write(String dir, String name, List<Function> fns) throws Exception {
        StringBuilder body = new StringBuilder();
        for (Function fn : fns) {
            DecompileResults res = decompile(fn);
            if (!res.decompileCompleted()) {
                body.append(String.format("// %s @ %s DECOMPILE FAILED: %s%n", fn.getName(), fn.getEntryPoint(), res.getErrorMessage()));
                continue;
            }
            Map<Long, Long> lines = new TreeMap<>();
            Set<Long> pyLines = new TreeSet<>();
            for (Iterator<PcodeOpAST> it = res.getHighFunction().getPcodeOps(); it.hasNext(); ) {
                PcodeOpAST op = it.next();
                if (op.getOpcode() == PcodeOp.CALL && op.getInput(0).getAddress().equals(traceback.getEntryPoint())) {
                    pair(op.getInput(2), op.getInput(3), lines, new HashSet<>());
                    constants(op.getInput(3), pyLines, new HashSet<>());
                }
            }
            String c = res.getDecompiledFunction().getC();
            for (Map.Entry<Long, Long> l : lines.entrySet())
                c = c.replace(String.format("= 0x%x;", l.getKey()), String.format("= 0x%x; /* py %d */", l.getKey(), l.getValue()));
            body.append(String.format("// %s @ %s py_line %s%n", fn.getName(), fn.getEntryPoint(), pyLines)).append(c);
        }
        try (PrintWriter out = new PrintWriter(Path.of(dir, name + ".c").toFile())) {
            out.print(body);
            out.println("\n// labels");
            legend.forEach((label, value) -> {
                if (Pattern.compile("\\b" + label + "\\b").matcher(body).find()) out.printf("//   %s = %s%n", label, value);
            });
        }
    }

    // The AddTraceback c_line and py_line arguments are merged by phi nodes from the
    // error branches; walking both phis in step pairs each c_line with its py_line.
    private void pair(Varnode c, Varnode p, Map<Long, Long> out, Set<PcodeOp> seen) {
        PcodeOp dc = c.getDef(), dp = p.getDef();
        if (c.isConstant() && p.isConstant()) out.put(c.getOffset(), p.getOffset());
        else if (isPhi(dc) && isPhi(dp) && dc.getParent() == dp.getParent()) {
            if (seen.add(dc)) for (int i = 0; i < dc.getNumInputs(); i++) pair(dc.getInput(i), dp.getInput(i), out, seen);
        } else if (isPhi(dc) && p.isConstant()) {
            if (seen.add(dc)) for (Varnode in : dc.getInputs()) pair(in, p, out, seen);
        } else if (isPhi(dp) && c.isConstant()) {
            if (seen.add(dp)) for (Varnode in : dp.getInputs()) pair(c, in, out, seen);
        } else if (isCopy(dc)) pair(dc.getInput(0), p, out, seen);
        else if (isCopy(dp)) pair(c, dp.getInput(0), out, seen);
    }

    private void constants(Varnode v, Set<Long> out, Set<PcodeOp> seen) {
        PcodeOp def = v.getDef();
        if (v.isConstant()) out.add(v.getOffset());
        else if ((isPhi(def) || isCopy(def)) && seen.add(def)) for (Varnode in : def.getInputs()) constants(in, out, seen);
    }

    private static boolean isPhi(PcodeOp op) {
        return op != null && op.getOpcode() == PcodeOp.MULTIEQUAL;
    }

    private static boolean isCopy(PcodeOp op) {
        return op != null && (op.getOpcode() == PcodeOp.COPY || op.getOpcode() == PcodeOp.CAST || op.getOpcode() == PcodeOp.INDIRECT);
    }

    private Set<String> strings(Function fn) {
        Set<String> out = new TreeSet<>();
        for (Instruction ins : currentProgram.getListing().getInstructions(fn.getBody(), true))
            for (Reference ref : ins.getReferencesFrom()) out.add(cstring(ref.getToAddress()));
        return out;
    }

    // value is the Python repr cython_tables.py prints: 'text' or b'bytes'.
    private String slotLabel(String value, Set<String> used) {
        String text = value.replaceFirst("^b?(['\"])(.*)\\1$", "$2");
        String base = (value.startsWith("b") ? "b_" : text.matches("[A-Za-z_][A-Za-z0-9_]*") ? "n_" : "k_")
                + text.replaceAll("[^A-Za-z0-9_]", "_");
        String label = base;
        for (int i = 2; !used.add(label); i++) label = base + "_" + i;
        return label;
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
