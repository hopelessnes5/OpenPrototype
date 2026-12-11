// @category Prototype RTX
// Read-only, bounded x86 instruction evidence for explicitly requested ranges.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import java.io.BufferedWriter;
import java.io.FileWriter;

public class ExportInstructionRanges extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 3 || args.length % 2 != 1 || args.length > 25)
            throw new IllegalArgumentException("output followed by up to 12 start/end pairs");
        try (BufferedWriter out = new BufferedWriter(new FileWriter(args[0]))) {
            out.write("Program: " + currentProgram.getName() + "\nImage base: " + currentProgram.getImageBase() + "\n");
            for (int i = 1; i < args.length; i += 2) {
                Address start = toAddr(args[i]);
                Address end = toAddr(args[i + 1]);
                out.write("\n--- " + start + " .. " + end + " ---\n");
                Instruction instruction = getInstructionAt(start);
                int count = 0;
                while (instruction != null && instruction.getAddress().compareTo(end) <= 0 && count++ < 512) {
                    out.write(instruction.getAddress() + "  " + instruction + "\n");
                    instruction = instruction.getNext();
                }
                if (instruction == null || count == 0) out.write("No decoded instruction at start.\n");
                if (count > 512) out.write("Instruction limit reached.\n");
            }
        }
    }
}
