# Architecture

ReSettlered IV turns the x86 code of Die Siedler IV Gold into C before the
build and links it with a native runtime. Nothing is emulated: the game's
functions run as compiled C, and the Windows functions they import are C
functions of the runtime.

```
player's game folder ──> recomp ──> gen/*.c ──┐
                          (Capstone)          ├──> cc ──> build/resettlered4
                         runtime/*.c ─────────┘
```

## Modules

`config/modules.json` lists the PE files to translate, in load order, each
with a config file in `config/` matched by sha256. Today: `S4_Main.exe`,
`MSVCRT.DLL`, `MSVCP60.DLL`. Every other DLL the game imports is either
implemented natively in `runtime/win32/` (the Windows DLLs) or still
missing (the game's own DLLs, Miles, Bink).

Each module gets a fixed base at translation time: its preferred base, the
config's `"base"`, or the next free 64 KiB slot if it has relocations.
The recompiler relocates the image to that base before analysing it, so
the generated code holds final absolute addresses; the runtime applies the
same relocation when it maps the player's file (`common/pe.c` is shared by
both, so the two cannot disagree).

| Module | Base | Size |
|---|---|---|
| `S4_Main.exe` | 0x00400000 | 0x636000 (no relocations, cannot move) |
| `MSVCRT.DLL` | 0x78000000 | 0x44000 |
| `MSVCP60.DLL` | 0x780c0000 | 0x61000 |

## The recompiler (`recomp/`)

`recomp GAME_DIR OUT_DIR [CONFIG_DIR]`, run by `make`.

1. **Load** (`recomp.c`): find each file case-insensitively, check its
   sha256 against the config, parse and map it (`common/pe.c`).
2. **Analyse** (`an.c`): recursive descent with Capstone from the entry
   point, the exports and the config's `extra_entries`. Then rounds of
   speculative exploration of candidate addresses:
   - a DLL's candidates are its relocated dwords that point into code;
   - `S4_Main.exe` has no relocations, so its candidates are aligned
     dwords in the data sections and immediates in known code. Only a
     candidate on a 16-byte boundary right after the end of another
     function (or alignment filler, or a section start) may become a new
     function: VC6 aligns functions that way, and one wrongly accepted
     candidate would block real code by overlapping it.
   A candidate is accepted only if everything it reaches decodes, stays in
   code and does not overlap known instructions.
3. **Jump tables**: VC6 `cmp reg, N; ja; jmp [reg*4 + table]`, with or
   without a byte table in between. A table may start with one unused slot
   (MSVCRT's `memmove`). A table jump in the generated code accepts any
   table target of its function, because `memmove` indexes one table with
   negative values and reads its neighbour.
4. **Generate** (`codegen.c`): one C function per guest function,
   `f_XXXXXXXX_orig`, with `f_XXXXXXXX` as a weak alias so a patch can
   replace it. x87 instructions use `runtime/fpu.h`. Instructions the
   generator does not support become a loud `rt_unimpl` call (54 today:
   MMX, plus a few in code that is probably data).

Output in `gen/`: `funcs.h`, `code_NNN.c` (150 functions per file),
`functable.c` (address to function, sorted), `modules.c` (name, file,
sha256, base, size, entry of each module), `analysis.log` (rejected
candidates with the reason, and every gap of 16 bytes or more in the code
that the analysis did not reach). The recompiler prints coverage per
module: 87.5% of `S4_Main.exe`'s code bytes, 99.1% of `MSVCRT.DLL`, 100%
of `MSVCP60.DLL`.

## The runtime (`runtime/`)

### Guest memory

All guest memory is one 4 GiB reservation at host address
0x100000000000, so a guest address `a` is `MEM + a` and generated code
needs no translation table.

| Guest range | Use |
|---|---|
| 0x00100000..0x00200000 | main thread stack (`ESP` starts at 0x001ffff0) |
| 0x00400000..0x00a36000 | `S4_Main.exe` |
| 0x00f00000 | heap handles (nothing stored there) |
| 0x40000000..0x78000000 | `VirtualAlloc` regions and the heaps |
| 0x78000000.. | translated DLLs |
| 0x7f000000.. | pseudo module handles of native DLLs, 64 KiB apart |
| 0x7ffde000 | thread information block (`fs` base) |
| 0x7ffdf000 | process environment block |
| 0xffeffff0 | return address of calls the runtime makes into the guest |
| 0xfff00000.. | magic addresses of native functions, 4 bytes apart |

Heaps (`mem.c`) keep their free lists on the host and only an 8-byte
header in guest memory, so a guest overrun damages its neighbour, as on
Windows, but not the allocator.

### Calls and returns

The `cpu` struct holds the registers. A guest `call` pushes the return
address on the guest stack, as the hardware would, and on a shadow stack of
expected return addresses, then calls the C function. `RET` sets
`cpu.last_ret` to the address it popped. If that differs from the expected
one (a `push addr; ret`, an unwinding `longjmp`), `rt_ret_mismatch` either
unwinds the host stack to the frame that expects it or runs the code at
that address as a continuation.

Indirect calls and jumps go through `rt_call` and `rt_jump`
(`dispatch.c`): a binary search in `gen_functable`, or a native function
if the address is in the magic range.

### Imports

The loader (`loader.c`) binds every import of every translated module:

- to an export of another translated module (forwarders followed);
- otherwise to a magic address from `native_address()` (`win32/native.c`).
  Every import gets one, implemented or not, so loading never fails.

A native function reads its stdcall arguments from the guest stack
(`ARG(n)`), sets `EAX` and pops its arguments (`RET_STD`). Implemented so
far: the parts of `KERNEL32` the C runtime and the game's start-up use
(`win32/kernel32.c`), `WINMM`'s timer (`winmm.c`) and `VERSION`
(`version.c`).

### Loud stops

Missing code stops the program with the address and what was expected:

- a call to an import without an implementation:
  `missing import kernel32!OpenMutexA, called from 0x0058283b`;
- a call or jump to an address the analysis did not translate, with the
  nearest function below and a hint to add it to `extra_entries`;
- a jump table slot that points somewhere unknown;
- an untranslated instruction, `int`, a divide error, a memory fault in
  guest memory (with the guest address).

Every stop prints the registers and the guest call stack from the shadow
stack. `-v` logs every native call with its caller.

### Start

`main.c` reserves memory, `load_modules()` maps and binds, then each DLL's
entry point runs with `DLL_PROCESS_ATTACH` after those of the modules it
imports from (`MSVCRT`, then `MSVCP60`), and finally the executable's
entry point.

### Files

The game believes it is installed at `C:\Settlers4` and starts in
`C:\Settlers4\Exe`. `vfs.c` maps paths below that root to the player's
game folder for reading and to the user folder (`--user-dir`) for
everything written; a file the game opens for writing is copied into the
user folder first. Names match case-insensitively on every host. Paths
outside the root do not exist. The runtime never writes to the game
folder.

### Threads

None yet. Miles (`mss32.dll`), Bink and the Game Channel client create
threads (see `game-notes.md`); the plan is one host thread per guest
thread, with a global lock so only one runs guest code at a time and
`YIELD_CHECK()` at loop back-edges to hand over.
