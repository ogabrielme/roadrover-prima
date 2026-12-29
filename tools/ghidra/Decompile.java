// Decompiles functions to a text file. Works in the Ghidra window and with analyzeHeadless.
//
// Arguments: OUTPUT REQUEST...
//   all                 every function
//   function:ADDRESS    the function that contains the address
//   create:ADDRESS      same, creating the function if Ghidra did not recognize it
//   pointers            the functions found only in tables of pointers, creating them
//   text:TEXT           the functions that use a UTF-16 or ASCII text that contains TEXT
//   refs:ADDRESS        lists the references to an address, without decompiling
//   import:NAME         the functions that call an imported function, such as CreateFileW
//   @FILE               reads the requests from a file, one per line
//
// Each function is preceded by its callers. Constants that point to a text or to an imported function are explained in a comment.
//@category Roadrover

import java.io.File;
import java.io.PrintWriter;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryAccessException;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.ExternalReference;
import ghidra.program.model.symbol.Reference;

public class Decompile extends GhidraScript {
    private static final int SECONDS_PER_FUNCTION = 60;
    private static final int MAX_THREADS = 8;
    private static final int TEXT_LIMIT = 200;
    private static final String FAILED = "// not decompiled: ";
    private static final Pattern CONSTANT = Pattern.compile("\\b(?:PTR_)?(?:DAT|u|s|LAB)_(?:\\w*_)?([0-9a-f]{8})\\b");

    private final Set<Function> functions = new LinkedHashSet<>();
    private PrintWriter out;
    private Memory memory;

    @Override
    public void run() throws Exception {
        List<String> arguments = new ArrayList<>(List.of(getScriptArgs()));
        if (arguments.isEmpty()) {
            arguments.add(askFile("Output file", "Save").getPath());
            arguments.addAll(List.of(askString("Requests", "Separated by ;").split("\\s*;\\s*")));
        }
        memory = currentProgram.getMemory();
        try (PrintWriter writer = new PrintWriter(new File(arguments.get(0)), StandardCharsets.UTF_8) {
            @Override
            public void println() {     // the same line ending on every system
                write('\n');
            }
        }) {
            out = writer;
            for (String argument : arguments.subList(1, arguments.size())) {
                if (argument.startsWith("@")) {
                    for (String line : Files.readAllLines(new File(argument.substring(1)).toPath())) {
                        if (!line.isBlank()) {
                            request(line.strip());
                        }
                    }
                }
                else {
                    request(argument);
                }
            }
            int failed = decompile();
            out.println("// " + functions.size() + " functions, " + failed + " not decompiled");
            println(functions.size() + " functions, " + failed + " not decompiled: " + arguments.get(0));
        }
    }

    private void request(String request) throws Exception {
        int colon = request.indexOf(':');
        String kind = colon < 0 ? request : request.substring(0, colon);
        String value = request.substring(colon + 1);
        switch (kind) {
            case "all":
                for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                    if (!f.isThunk()) {
                        functions.add(f);
                    }
                }
                break;
            case "pointers":
                createFromPointers();
                break;
            case "function":
                add(getFunctionContaining(toAddr(value)), request);
                break;
            case "create":
                Address address = toAddr(value);
                if (getFunctionContaining(address) == null) {
                    disassemble(address);
                    createFunction(address, null);
                }
                add(getFunctionContaining(address), request);
                break;
            case "refs":
                out.println("// references to " + value);
                references(toAddr(value), false);
                break;
            case "text":
                boolean found = findText(value, StandardCharsets.UTF_16LE) | findText(value, StandardCharsets.US_ASCII);
                if (!found) {
                    out.println("// not found: " + request);
                }
                break;
            case "import":
                boolean imported = false;
                for (Function f : currentProgram.getFunctionManager().getExternalFunctions()) {
                    if (f.getName().equals(value)) {
                        out.println("// references to " + value);
                        callers(f);
                        imported = true;
                    }
                }
                if (!imported) {
                    out.println("// not imported: " + request);
                }
                break;
            default:
                throw new IllegalArgumentException("unknown request: " + request);
        }
    }

    private void add(Function f, String request) {
        if (f == null) {
            out.println("// no function: " + request);
        }
        else {
            functions.add(f);
        }
    }

    /** Lists the references to an address and, if asked, adds the functions they are in. */
    private void references(Address address, boolean decompile) {
        for (Reference r : getReferencesTo(address)) {
            Function f = getFunctionContaining(r.getFromAddress());
            out.println("//   " + r.getFromAddress() + " " + (f == null ? "outside a function" : f.getName()));
            if (decompile && f != null && !f.isThunk()) {
                functions.add(f);
            }
        }
    }

    /** Calls to an imported function go through small functions, the thunks. */
    private void callers(Function imported) {
        references(imported.getEntryPoint(), true);
        Address[] thunks = imported.getFunctionThunkAddresses(true);
        if (thunks != null) {
            for (Address thunk : thunks) {
                references(thunk, true);
            }
        }
    }

    private boolean findText(String text, Charset charset) throws Exception {
        byte[] bytes = text.getBytes(charset);
        int width = charset == StandardCharsets.US_ASCII ? 1 : 2;
        Address from = currentProgram.getMinAddress();
        boolean found = false;
        while (from != null && (from = memory.findBytes(from, bytes, null, true, monitor)) != null) {
            Address start = from;
            for (int i = 0; i < TEXT_LIMIT && printable(start.subtract(width), width); i++) {
                start = start.subtract(width);
            }
            out.println("// \"" + readText(start, width) + "\" at " + start);
            references(start, true);
            found = true;
            from = from.add(width);
        }
        return found;
    }

    private boolean printable(Address address, int width) {
        try {
            int c = width == 1 ? memory.getByte(address) & 0xFF : memory.getShort(address) & 0xFFFF;
            return c >= 32 && c < 127 || c == '\n' || c == '\r' || c == '\t';
        }
        catch (MemoryAccessException e) {
            return false;
        }
    }

    private String readText(Address address, int width) {
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < TEXT_LIMIT && printable(address, width); i++, address = address.add(width)) {
            try {
                s.append((char) (width == 1 ? memory.getByte(address) & 0xFF : memory.getShort(address) & 0xFFFF));
            }
            catch (MemoryAccessException e) {
                break;
            }
        }
        return s.toString().replace("\\", "\\\\").replace("\r", "\\r").replace("\n", "\\n").replace("\t", "\\t").replace("\"", "\\\"");
    }

    /** The text at an address, if it looks like one: at least 2 characters in UTF-16 or 5 in ASCII, and a terminator. */
    private String textAt(Address address) {
        for (int width = 2; width > 0; width--) {
            Address end = address;
            int length = 0;
            while (length < 1000 && printable(end, width)) {
                end = end.add(width);
                length++;
            }
            try {
                int last = width == 1 ? memory.getByte(end) : memory.getShort(end);
                if (length >= (width == 1 ? 5 : 2) && last == 0) {
                    return readText(address, width);
                }
            }
            catch (MemoryAccessException e) {
                // the text reached the end of the block: not a text
            }
        }
        return null;
    }

    /** The imported function whose address the loader stores here, or null. */
    private String importAt(Address address) {
        for (Reference r : getReferencesFrom(address)) {
            if (r instanceof ExternalReference) {
                return ((ExternalReference) r).getLabel();
            }
        }
        return null;
    }

    /** The code keeps the address of a text in a constant next to the function, shown as DAT_. */
    private String withTexts(String line) {
        List<String> texts = new ArrayList<>();
        Matcher m = CONSTANT.matcher(line);
        while (m.find()) {
            Address address = toAddr(m.group(1));
            String text = null;
            try {
                Address target = toAddr(memory.getInt(address) & 0xFFFFFFFFL);
                String function = importAt(target);
                if (function != null) {
                    texts.add(function);
                    continue;
                }
                text = textAt(target);
            }
            catch (MemoryAccessException e) {
                // a variable
            }
            if (text == null) {
                text = textAt(address);
            }
            if (text != null) {
                texts.add("\"" + text + "\"");
            }
        }
        return texts.isEmpty() ? line : line + "   // " + String.join(" | ", texts);
    }

    /** Creates the functions that are only called through tables of pointers, which Ghidra does not always recognize. */
    private void createFromPointers() throws Exception {
        int created = 0;
        for (MemoryBlock block : memory.getBlocks()) {
            if (block.isExecute() || !block.isInitialized()) {
                continue;
            }
            Address address = block.getStart();
            for (long left = block.getSize(); left >= 4; left -= 4, address = address.addWrap(4)) {
                monitor.checkCancelled();
                Address target = toAddr(memory.getInt(address) & 0xFFFFFFFFL);
                MemoryBlock code = memory.getBlock(target);
                if (code == null || !code.isExecute() || target.getOffset() % 4 != 0 || getFunctionContaining(target) != null ||
                    !startsFunction(target)) {
                    continue;
                }
                disassemble(target);
                Function f = createFunction(target, null);
                if (f != null) {
                    functions.add(f);
                    created++;
                }
            }
        }
        out.println("// " + created + " functions created");
    }

    /** ARM functions of this compiler start by saving registers: STMDB SP!, {..., LR} or MOV R12, SP. */
    private boolean startsFunction(Address address) throws MemoryAccessException {
        int instruction = memory.getInt(address);
        return (instruction & 0xFFFF4000) == 0xE92D4000 || instruction == 0xE1A0C00D || instruction == 0xE52DE004;
    }

    private int decompile() throws Exception {
        int threads = Math.max(1, Math.min(MAX_THREADS, Runtime.getRuntime().availableProcessors() - 1));
        ExecutorService pool = Executors.newFixedThreadPool(threads);
        BlockingQueue<DecompInterface> decompilers = new ArrayBlockingQueue<>(threads);
        for (int i = 0; i < threads; i++) {
            DecompInterface decompiler = new DecompInterface();
            decompiler.openProgram(currentProgram);
            decompilers.add(decompiler);
        }
        int failed = 0, done = 0;
        try {
            List<Future<String>> results = new ArrayList<>();
            for (Function f : functions) {
                results.add(pool.submit(() -> {
                    DecompInterface decompiler = decompilers.take();
                    try {
                        return code(decompiler.decompileFunction(f, SECONDS_PER_FUNCTION, monitor));
                    }
                    finally {
                        decompilers.add(decompiler);
                    }
                }));
            }
            monitor.initialize(functions.size());
            for (Function f : functions) {
                monitor.checkCancelled();
                String code = results.get(done).get();
                results.set(done++, null);
                monitor.incrementProgress(1);
                if (done % 1000 == 0) {
                    println(done + " of " + functions.size());
                }
                out.println();
                out.println("// ======== " + f.getName() + " @ " + f.getEntryPoint());
                for (Reference r : getReferencesTo(f.getEntryPoint())) {
                    Function caller = getFunctionContaining(r.getFromAddress());
                    out.println("// from " + r.getFromAddress() + (caller == null ? "" : " " + caller.getName()));
                }
                out.print(code);
                failed += code.startsWith(FAILED) ? 1 : 0;
            }
        }
        finally {
            pool.shutdownNow();
            pool.awaitTermination(SECONDS_PER_FUNCTION, TimeUnit.SECONDS);
            for (DecompInterface decompiler : decompilers) {
                decompiler.dispose();
            }
        }
        return failed;
    }

    private String code(DecompileResults result) {
        if (!result.decompileCompleted()) {
            return FAILED + result.getErrorMessage().strip() + "\n";
        }
        StringBuilder s = new StringBuilder();
        for (String line : result.getDecompiledFunction().getC().split("\\R")) {
            if (!line.isBlank()) {
                s.append(withTexts(line)).append('\n');
            }
        }
        return s.toString();
    }
}
