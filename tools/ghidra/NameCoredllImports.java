// Names the functions that Manager.exe imports from coredll.dll by ordinal, such as Ordinal_168 (CreateFileW).
// The argument is the JSON file created by tools/firmware/list_exports.py --json. Without it, the script asks for the file.
//@category Roadrover

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.HashMap;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.symbol.ExternalLocation;
import ghidra.program.model.symbol.ExternalLocationIterator;
import ghidra.program.model.symbol.ExternalManager;
import ghidra.program.model.symbol.SourceType;

public class NameCoredllImports extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] arguments = getScriptArgs();
        File file = arguments.length > 0 ? new File(arguments[0]) : askFile("Exports of coredll.dll", "Open");
        String json = new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8);
        Map<String, String> names = new HashMap<>();
        Matcher m = Pattern.compile("\"(\\d+)\"\\s*:\\s*\"([^\"]+)\"").matcher(json);
        while (m.find()) {
            names.put("Ordinal_" + m.group(1), m.group(2));
        }

        int named = 0, unknown = 0;
        ExternalManager externals = currentProgram.getExternalManager();
        for (String library : externals.getExternalLibraryNames()) {
            if (!library.equalsIgnoreCase("coredll.dll")) {
                continue;
            }
            ExternalLocationIterator locations = externals.getExternalLocations(library);
            while (locations.hasNext()) {
                ExternalLocation location = locations.next();
                String label = location.getLabel();
                if (names.containsKey(label)) {
                    location.getSymbol().setName(names.get(label), SourceType.IMPORTED);
                    named++;
                }
                else if (label.startsWith("Ordinal_")) {
                    unknown++;
                }
            }
        }
        println(named + " functions named, " + unknown + " ordinals not found in the file");
    }
}
