---
name: technical-decisions
description: Non-obvious technical decisions of the recompiler and runtime that are not visible from one file
metadata:
  type: project
---

- Every module is relocated by the recompiler to a fixed base (its preferred base unless it collides), so generated code holds absolute addresses; the runtime maps the player's files and applies the same relocation (`common/pe.c` is shared for that reason).
- Imports of untranslated OS DLLs resolve to magic guest addresses at 0xFFF00000 and up; `rt_call` runs the native handler there. A missing import still gets an address and stops loudly with its name when called.
- `cpu` is one global struct like in ReSettlered II; guest threads (Miles, Bink) will run one at a time under a lock, with the CPU state swapped on a switch.
- `S4_Main.exe` has no relocations, so analysis candidates are guessed from data and immediates. Only 16-byte-aligned candidates right after another function's end (or filler, or a section start) may become functions; without that rule garbage functions overlapped real ones and coverage was 70.8% instead of 87.5%.
- The game sees itself installed at `C:\Settlers4` (cwd starts at `C:\Settlers4\Exe`); `runtime/vfs.c` reads below that root from the user folder first, then the game folder, and writes only to the user folder.

**Why:** keeps generated code simple and fast, and every missing piece visible.
**How to apply:** check CONTINUATION.md for the current state; related: [[project-overview]].
