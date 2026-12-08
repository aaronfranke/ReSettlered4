# Development

## Setup

You need your own copy of Die Siedler IV Gold (the GOG version,
`S4_Main.exe` 2.50.1516). Nothing of the game is part of this repository.

**Windows**: MSYS2, and in the **UCRT64** shell (SDL3 is for the window;
the build copies `SDL3.dll` next to the program):

```
pacman -S --needed make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sdl3 \
    mingw-w64-ucrt-x86_64-python
```

From PowerShell or another shell, run commands through it:

```
$env:MSYSTEM = "UCRT64"
C:\msys64\usr\bin\bash.exe -lc "cd /c/path/to/checkout && make"
```

**Linux**: gcc or clang, make, SDL3 3.4.20 or newer, Python 3. With
pkg-config and SDL3's development package the build takes SDL from
there. Without them (Fedora Atomic and other systems with a read-only
`/usr` usually have only the library) it falls back to the headers in
`third_party/SDL3` and links the installed `libSDL3.so.0`. Both programs
build and run on Linux (the owner's laptop, Fedora Aurora 45).

Third-party code in `third_party/`: Capstone (the recompiler's
disassembler), stb_truetype and Liberation Sans (the runtime's text),
SDL3's public headers (the Linux fallback above), the LZMA SDK's decoder
and tinf (the launcher unpacking GOG's offline installer).
`tools/bin2c.c` builds the fonts into the program.

Point `orig` in the checkout at the installed game. git ignores `orig*`.

```
New-Item -ItemType Junction -Path orig -Target "C:\GOG Games\Settlers 4 Gold"   # Windows
ln -s /path/to/settlers4 orig                                                  # Linux
```

On Windows, remove the junction only with `cmd /c rmdir orig`, which
deletes the link and leaves the game alone.

## Building

```
make                  # recompiler, then gen/ from the game, then build/resettlered4 (all cores)
make GAME=/other/copy # another copy of the game (paths without spaces)
make tcc              # build/resettlered4-tcc, the program for players: without -g its launcher window, with -g GAME it translates the game into the user folder and compiles it with TinyCC at start (docs/launcher.md)
make shaders          # runtime/shaders/ into runtime/gpu_shaders.h (committed)
make dist             # the package for players of this system in dist/ (tools/package.sh): on Windows dist/ReSettlered4/ and a zip
tools/hot-module.sh gen build/tcc resettlered4-tcc.exe   # gcc -O1 over gen/hot/ into the module make tcc's program loads (docs/architecture.md, Start)
make clean            # build/
make clean-gen        # gen/
```

`make dist` bundles the host GCC and binutils, records their package
versions and sources in `licenses/gcc/`, and compiles and links a small
module with the bundled tools before archiving. On Linux, packaging uses
`patchelf`, `appimagetool` (from `$APPIMAGETOOL` or `PATH`) and the
Debian, Ubuntu or Fedora package database. Set
`GCC=gcc-11` to select the same compiler as the Ubuntu CI job. On arm64
Linux the files are named `linux-aarch64` and `appimagetool` must be the
aarch64 one. Without an ARM machine, an x86-64 Linux with qemu-user in
binfmt (`/proc/sys/fs/binfmt_misc/qemu-aarch64`) builds and runs the
arm64 package in `podman run --arch arm64 ubuntu:22.04`, slowly; a
test tool only, players run it natively. An AppImage (appimagetool's
too) runs there only as a copy with bytes 8 to 10 set to zero: qemu's
binfmt mask wants zeros where AppImages keep their `AI\x02` mark. On Windows,
package in MSYS2 UCRT64 with `curl` and `zstd` available for licence
notices taken from MSYS2 source archives.

The Windows installer is made from `dist/ReSettlered4` by Inno Setup 6.7 or
newer (`winget install JRSoftware.InnoSetup`), in `packaging/windows`:
`ISCC /DVersion=VERSION /DSource=..\..\dist\ReSettlered4
/DOutput=..\..\dist installer.iss`.

The GPU shaders are compiled for every SDL_GPU backend ahead of time:
SPIR-V for Vulkan (`glslc` from shaderc), MSL for Metal and HLSL for
Direct3D 12 (`spirv-cross`), and the HLSL to DXBC (`fxc` from the Windows
SDK; set `FXC` if it is elsewhere). The result is committed, so only
someone changing a shader needs these tools (MSYS2:
`pacman -S mingw-w64-ucrt-x86_64-shaderc mingw-w64-ucrt-x86_64-spirv-cross`).

`make` runs as many jobs as there are cores unless `-j` is given (GNU
Make 4.4 and newer; older versions ignore that and need `-j`). It reruns
the recompiler when the sources of `recomp/`, Capstone or `config/*.json`
change, and rebuilds only the generated files whose text changed. A
rebuilt recompiler binary alone (after `make clean`) does not regenerate:
the same sources give the same files. Measured on 16 cores (December
2026): the recompiler about 6 seconds, compiling the generated code (about
200 files) about 1.5 minutes, linking the 200 MB program with its debug
information about 75 seconds with GNU ld. `make clean` is rarely needed;
a generated object is written under a temporary name first, so a build
stopped with Ctrl+C cannot leave a broken one behind.

## Running

```
build/resettlered4 -g orig --headless --user-dir SCRATCH/user
```

| Option | Meaning |
|---|---|
| `-g DIR` | the game's install folder (holding `Exe/`, `Gfx/`, ...) |
| `--user-dir DIR` | where everything the game writes goes; default: the system's per-user data folder (`%APPDATA%\ReSettlered4` on Windows), none when headless |
| `--headless` | no window; sound goes to SDL's dummy driver, which plays nothing at the real rate |
| `--log FILE` | also write the log to a file |
| `--screenshot F` | write the last frame to `F` (BMP) at exit and on a stop |
| `--exit-after MS` | leave after `MS` milliseconds; with `--screenshot` a test of what the game shows |
| `--click MS:X,Y` | left click at `X,Y` (display mode pixels) after `MS` milliseconds; repeatable, works headless |
| `--drag MS:X,Y:DX,DY` | press the right button at `X,Y` after `MS` milliseconds, move the pointer by `DX,DY` every 16 ms for a second from wherever the game put it, release; for testing scrolling headless or in a window without touching the real pointer (at most one step per pass of the message loop, so a slow run moves less; a window test with real input is in CONTINUATION.md) |
| `--type MS:TEXT` | type `TEXT` after `MS` milliseconds as key presses and `WM_CHAR`; `|` is Enter; repeatable |
| `--wav FILE` | also write the sound output to `FILE` (WAV, 48 kHz, 16-bit stereo), to check sound in headless runs |
| `--fps` | log the frames shown per second every five seconds |
| `--display N` | open the window on display `N`, counted in SDL's order from 1 (the log names it); with `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0` in the environment the window does not take the focus, so a test window can run on a second monitor while someone uses the first |
| `--profile MS:FILE` | from `MS` milliseconds on, sample which game function runs every millisecond; the report (per module, then every function sampled with its count, most first) goes to `FILE` at exit (give a Windows path on Windows) |
| `--gen DIR` | `make tcc` build: compile the generated sources in `DIR` instead of translating the game into `gen/` in the user folder |
| `--script FILE` | `resettlered4-tcc` without `-g`: a test script for the launcher window (docs/launcher.md, step 2) |
| `--launched` | set by the launcher window for the game it starts: the log is appended to, and a stop shows no message box (the window shows it) |
| `--set KEY=N` | a runtime setting or patch switch (`runtime/patchlist.h`) over `settings.ini` in the user folder; repeatable. `--set skip_intro=1` skips all three startup videos |

The logo videos and the intro play first; a left click skips each one,
so the chains below start with `--click 3000:300,300 --click 5000:300,300
--click 7000:300,300`. With `--set skip_intro=1` none of them plays and
the main menu is up within 8 seconds of a headless start.

A free game on the first map, headless:
`--click 22000:630,254 --click 27000:550,420 --click 33000:700,548 --click 40000:700,548 --click 47000:700,548 --exit-after 120000`
(Single Player, the map picture, start, start, start); the map runs
from about 60 seconds. Then saving:
`--click 68000:22,60 --click 70000:90,521 --type 72000:test1 --click 75000:40,573`.
Loading it from the main menu:
`--click 22000:630,394 --click 27000:360,345 --click 31000:340,121 --click 33000:700,548`.
The first Roman mission: `--click 22000:630,254 --click 27000:440,170 --click 32000:295,163 --click 37000:700,548`.

The main menu is up about 15 to 20 seconds into a headless run. For
example, `--click 22000:630,254 --exit-after 30000 --screenshot shot.bmp`
opens "Single Player" and saves that screen.
| `-v` | also log the game's own debug output (`OutputDebugStringA`) and the runtime's repeating lines (display modes, threads, windows); twice, every native call with its caller too |

Tests use a scratch user folder, never a player's real data. The runtime
only ever reads the game folder. Screenshots show the game's artwork:
look at them, but never commit them.

## When it stops

The runtime stops loudly at the first thing it cannot do. What to do for
each message:

- `missing import DLL!Name, called from ADDR`: implement `Name` in
  `runtime/win32/<dll>.c` (`USER32`'s windows, messages and mouse:
  `window.c`; `GetDC`, `ReleaseDC` and `DrawTextA` live in `gdi32.c`;
  COM methods such as `IDirectDrawSurface7::Lock` in `ddraw.c` or
  `d3d.c`) and add it to that file's export table. Look at
  what the caller expects first (disassemble around `ADDR`); write what you
  learn about the game into `docs/game-notes.md`.
- `call to untranslated address ADDR`: the analysis missed code. Check
  that `ADDR` really is code, then add it to `extra_entries` in the
  module's config (`config/*.json`) and rebuild. If it was called "from
  the runtime" during an exception, it is a handler or funclet the C++ EH
  pass (`eh_seeds` in `recomp/an.c`) should have found: fix the pass
  rather than the config.
- `jump table at ADDR selected TARGET, which the analysis did not find`:
  the table's bounds are wrong; see `find_table` in `recomp/an.c`.
- `untranslated instruction at ADDR`: extend `recomp/codegen.c`.
- `LoadLibraryA("x.dll"): not a translated module`: add the DLL to
  `config/modules.json` with `"on_demand": true` (a DLL the game ships
  and loads itself) or to the native DLL list in
  `runtime/win32/kernel32.c` (Windows DLLs).

- `host fault (signal N) at ADDR, host code at PC (module+offset)`: the
  program itself crashed, not the game's code; the host call stack
  names the modules (on Linux and macOS with symbols). Code no module
  holds is TinyCC's.

Each stop prints the registers, the guest call stack and the host call
stack.

## Reading the generated code

Every guest function `X` is `f_X_orig` in some `gen/code_NNN.c`, with the
original instruction above each statement:

```
    /* 00582835: call dword ptr [0x5c1348] ; KERNEL32.dll!OpenMutexA */
```

The functions a module's config lists under `"hot"` are in
`gen/hot/code_NNN.c`, together with every function they jump into (a
jump keeps no shadow-stack entry, so `--profile` counts its time for the
function that jumped). The lists come from `--profile` runs of the TinyCC
build (docs/tests/performance.md, The hot list).

`gen/analysis.log` lists rejected candidates and every unreached gap of 16
bytes or more in the code (`gap ADDR+SIZE: first bytes`): a gap that
starts with a function prologue is a function the analysis missed.

`python tools/pescan.py orig` prints headers, sections, imports, exports
and hashes of every PE file of the game.

## Conventions

- Game addresses live in `config/*.json` and `docs/game-notes.md`, never in
  `runtime/`. Addresses in docs and comments are the GOG version's.
- No address or structure is guessed: find it in the binary first.
- Comments say why. No em or en dashes anywhere.
- Fixes and features are switchable patches on top of the original code,
  which stays available.
