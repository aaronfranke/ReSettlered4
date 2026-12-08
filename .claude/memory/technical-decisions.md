---
name: technical-decisions
description: Non-obvious technical decisions of the recompiler and runtime that are not visible from one file
metadata:
  type: project
---

- Every module is relocated by the recompiler to a fixed base (its preferred base unless it collides), so generated code holds absolute addresses; the runtime maps the player's files and applies the same relocation (`common/pe.c` is shared for that reason).
- Imports of untranslated OS DLLs resolve to magic guest addresses at 0xFFF00000 and up; `rt_call` runs the native handler there. A missing import still gets an address and stops loudly with its name when called.
- `cpu` is one global struct like in ReSettlered II; guest threads (Miles, Bink) will run one at a time under a lock, with the CPU state swapped on a switch.
- `S4_Main.exe` has no relocations, so analysis candidates are guessed from data and immediates. Only 16-byte-aligned candidates right after another function's end (or filler, or a section start) may become functions; without that rule garbage functions overlapped real ones and coverage was 70.8% instead of 87.5% (the old count over all code bytes; since 2026-12-07 padding and data are left out).
- The CPU the runtime presents is a Pentium MMX class part: `cpuid` reports FPU, TSC and MMX only (the code generator has no CMOV or SSE), and `EFLAGS` keeps the AC and ID bits written by `popfd`. The game refuses to start without MMX and detects `cpuid` by toggling ID, so dropping either makes it quit with the MMX message.
- Native functions call guest callbacks (window procedures, SEH handlers) with `guest_call()`; when it returns false an exception moved control to an outer guest frame and the native must return at once without touching the stack.
- x87 registers (`fpreg`) are `double` on every host (owner, 2026-12-07), not the 80-bit `long double` of x86-64 Linux: the game sets 24-bit precision itself, Windows and Linux compute alike, and TinyCC's x87 code was slow (Linux 30 to 37 fps). ReSettlered II still differs here.
- The game sees itself installed at `C:\Settlers4` (cwd starts at `C:\Settlers4\Exe`); `runtime/vfs.c` reads below that root from the user folder first, then the game folder, and writes only to the user folder.
- GfxEngine locked the hardware scene once per frame to draw the selection outline. The `gpu_selection_outline` patch draws the four edges on that surface before the normal end-of-scene work. The original drawing path is available with `gpu_selection_outline=0`.

**Why:** keeps generated code simple and fast, and every missing piece visible.
**How to apply:** check CONTINUATION.md for the current state; related: [[project-overview]].
