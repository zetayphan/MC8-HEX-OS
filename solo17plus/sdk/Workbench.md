# Workbench 2.0

Press **Ctrl+Alt+R**, open **F7 Workbench** and choose **+ Project**. Enter a lowercase name such as wave. The current draft becomes projects/wave/main.asm. **+ File** creates a module in the same folder. Each file runs independently. **Folder** reveals the source in Files. Use **Save disk** to keep changes.

Click a source tab to select it and click again to edit in Lite. F7 uses the live draft. Next file cycles all saved .asm files and the example. Source highlighting distinguishes opcodes, registers, constants and comments.

Click an executable source line to set or clear a breakpoint. Run pauses before the marked instruction. Step executes one instruction. Continue resumes to the next stop. The source display highlights the next instruction and the register display marks the last changes. Reset clears the registers and execution position. It preserves the live M14 chip. Editing or switching sources clears breakpoints.

Save CSV writes results beside a project file. Other results go in workbench/. Ask VXi11 can diagnose the current source and review changes after a run.

The straight-line MC-8 ASM interpreter adds OR, MOD, DIV, SHL and SHR with immediate operands. Division and remainder are unsigned. Zero divisors and shifts outside 0 to 31 are rejected before running. Try this example with a stop on line 3. The result is 42.

```
MOV R0, 10
SHL R0, 2
OR R0, 2
```
