# Coverage

How much of the game is recompiled, module by module. Every PE module
the game ships is translated from x86 to C before the build; Windows,
DirectX and the hardware are not translated but written natively in
`runtime/` (second table).

This is recompilation, not decompilation: the output is C that does
what the machine code does, register by register, not readable source.
Coverage is the share of a module's code bytes that the static analysis
reached and translated. The rest is partly data and padding in the code
section and partly functions nothing in the module points to; when the
game does reach an untranslated address, it stops with that address, and
the address goes into the module's `config/*.json` as an extra entry.

Numbers verified on 2026-12-07 after the graphics panel's hook gained
the mode change as a target (unchanged).
The recompiler prints one line per module and lists gaps in
`gen/analysis.log`.

## Translated modules

| Module | What it is | Code | Functions | Instructions | Coverage |
|---|---|---|---|---|---|
| `S4_Main.exe` | the game: simulation, menus, main loop | 1790 KiB | 16650 | 514698 | 90.3% |
| `GfxEngine.dll` | graphics engine, software renderer and Direct3D path | 188 KiB | 435 | 52494 | 96.1% |
| `GuiEngine2.dll` | menu and panel widgets, GDI text | 30 KiB | 160 | 9199 | 90.8% |
| `EventEngine.dll` | input events | 5 KiB | 118 | 1643 | 97.4% |
| `SoundEngine.dll` | the game's sound layer over Miles | 15 KiB | 317 | 5182 | 97.3% |
| `VideoEngine.dll` | the game's video layer over Bink | 1 KiB | 45 | 338 | 91.0% |
| `EconomyAI.dll` | computer players | 83 KiB | 747 | 24999 | 83.5% |
| `MapAccess.dll` | map file access | 22 KiB | 173 | 3521 | 51.4% |
| `MapGenerator.dll` | random maps | 28 KiB | 93 | 8794 | 97.2% |
| `SaveGameAccess.dll` | saved game files | 19 KiB | 161 | 2863 | 49.2% |
| `RTComp.dll` | graphics decompression | 92 KiB | 276 | 26864 | 84.9% |
| `Utility.dll` | helpers | 79 KiB | 329 | 26907 | 96.6% |
| `BB_Support.dll` | Blue Byte support library | 12 KiB | 232 | 3878 | 98.7% |
| `S4_BBGCClient.dll` | Blue Byte Game Channel client (online, long gone) | 31 KiB | 531 | 8529 | 79.1% |
| `mss32.dll` | Miles Sound System 6.1 | 241 KiB | 1224 | 73205 | 94.7% |
| `mp3dec.asi` | Miles MP3 decoder (music) | 64 KiB | 256 | 19436 | 93.9% |
| `mssv12.asi` | Miles voice codec | 104 KiB | 475 | 32065 | 93.1% |
| `mssv29.asi` | Miles voice codec | 107 KiB | 508 | 33169 | 93.4% |
| `binkw32.dll` | Bink video | 205 KiB | 675 | 60431 | 96.6% |
| `MSVCRT.DLL` | Visual C++ 6 C runtime | 190 KiB | 1461 | 68371 | 99.2% |
| `MSVCP60.DLL` | Visual C++ 6 C++ library | 167 KiB | 3454 | 62117 | 100% |
| `MSVCIRT.DLL` | Visual C++ 6 iostreams | 28 KiB | 578 | 10554 | 100% |
| **All 22** | | **3501 KiB** | **28898** | **1049257** | **92.0%** |

The total weighs each module by its code size. `MapAccess.dll` and
`SaveGameAccess.dll` are low because much of their code is reached only
through tables the analysis does not see yet, but loading maps and
saving games work: what the game needed so far was found and stopped
loudly where it was not.

## Written natively

These Windows parts are not translated: the game's calls into them land
in C functions of the runtime. Only what the game calls exists; any
other function or COM method stops with its name.

| Windows part | Runtime file | What is there |
|---|---|---|
| `KERNEL32` | `runtime/win32/kernel32.c`, `seh.c` | files, file mappings, heaps, modules, threads, events, mutexes, waits, critical sections, locale, exceptions |
| `USER32` | `runtime/win32/window.c`, `user32.c` | windows, message queue, timers, mouse and keyboard, cursors, resources |
| `GDI32` | `runtime/win32/gdi32.c` | bitmaps, DCs, fonts and text (Liberation Sans for Arial) |
| `ADVAPI32` | `runtime/win32/advapi32.c` | registry (in memory) |
| `WINMM` | `runtime/win32/winmm.c` | timer; no mixer, no microphone |
| `OLEAUT32`, `VERSION`, `DBGHELP` | `oleaut32.c`, `version.c`, `dbghelp.c` | the few functions called |
| DirectDraw 7 | `runtime/win32/ddraw.c` | surfaces in software (RGB565), flips, blits, color keys, clipper |
| Direct3D 7 | `runtime/win32/d3d.c`, `runtime/gpu.c` | the device GfxEngine's hardware path uses, drawing on the graphics card with SDL_GPU |
| DirectSound | `runtime/win32/dsound.c` | buffers mixed in software on SDL audio |

The host side (window, picture, input, sound output, graphics card) is
SDL3: `runtime/video.c`, `runtime/audio.c` and `runtime/gpu.c`.
