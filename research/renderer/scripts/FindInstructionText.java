// @category Prototype RTX
// Bounded, read-only search through decoded instructions in an address range.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Function;
import java.io.BufferedWriter;
import java.io.FileWriter;

public class FindInstructionText extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length != 4) throw new IllegalArgumentException("output start end text");
        Address start = toAddr(args[1]), end = toAddr(args[2]);
        if (start.compareTo(end) > 0 || end.subtract(start) > 0x200000)
            throw new IllegalArgumentException("range must be forward and at most 2 MiB");
        String needle = args[3].toLowerCase();
        InstructionIterator instructions = currentProgram.getListing().getInstructions(new AddressSet(start, end), true);
        try (BufferedWriter out = new BufferedWriter(new FileWriter(args[0]))) {
            out.write("Program: " + currentProgram.getName() + "\nImage base: " + currentProgram.getImageBase()
                + "\nRange: " + start + ".." + end + "\nText: " + needle + "\n");
            int matches = 0;
            while (instructions.hasNext() && !monitor.isCancelled()) {
                Instruction instruction = instructions.next();
                if (!instruction.toString().toLowerCase().contains(needle)) continue;
                Function f = getFunctionContaining(instruction.getAddress());
                out.write(instruction.getAddress() + "  " + instruction + "  function="
                    + (f == null ? "unknown" : f.getEntryPoint()) + "\n");
                if (++matches == 512) { out.write("Match limit reached.\n"); break; }
            }
            out.write("Matches: " + matches + "\n");
        }
    }
}
