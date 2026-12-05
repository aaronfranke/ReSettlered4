---
name: project-overview
description: What this project is, its scope, and the owner's standing decisions about how it is built
metadata:
  type: project
---

A static recompiler for Die Siedler IV Gold: the game's PE modules (`S4_Main.exe`, its own DLLs, the shipped Miles, Bink and VC6 runtime DLLs) are translated to C and linked with a native runtime that provides Win32, DirectX and the platform. Its method and repo layout follow ReSettlered II, the same owner's recompiler for Die Siedler II.

Standing decisions by the owner:
- Recompiler in C with Capstone; build with one Makefile (`make` recompiles and builds).
- Miles (`mss32.dll`, `.asi`) and Bink (`binkw32.dll`) are translated like the game, not replaced; revisit only if translating them proves worse once sound work starts.
- MSVCRT, MSVCP60 and MSVCIRT are translated too; only the OS DLLs (KERNEL32, USER32, GDI32, DDRAW, DSOUND, WINMM, ...) are native.
- Runs on Windows, Linux and macOS (Windows and Linux first); Android only when the owner asks. Patches and mods must be possible, as in ReSettlered II.
- Software renderer (`PureSoftwareMode`) before Direct3D; editor and multiplayer later.

**Why:** the original behaviour exactly, no rewritten logic, no emulation.
**How to apply:** follow ReSettlered II's patterns where the platform allows; ask product questions as multiple choice with a recommendation. Technical choices: [[technical-decisions]].
