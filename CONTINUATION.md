# Continuation

Where the work stands and everything needed to pick it up, on this
machine or another. Read `CLAUDE.md` first, then this file, then
`docs/roadmap.md`, `docs/architecture.md` and `docs/game-notes.md`.
Delete this file when its points live in the docs.

## State in one paragraph

The whole game is translated (22 modules) and runs natively **into a
map**: start-up, GfxEngine's Direct3D capability check, Miles with
DirectSound on SDL audio, the logo and intro videos (a click skips
each), the main menu with music, then by mouse Single Player, Map Settings,
Game Settings and the briefing, and the free game on "Aeneas" starts and
runs at 1280x1024, drawn on the graphics card through SDL_GPU (the
software renderer with `software_render` on or without a usable card;
before 2026-12-06 software was the default). Checked by
screenshots at each step, headless with scripted clicks (`--click`):
landscape, buildings, settlers and the side panel look right. The owner
has played free games and campaign missions; saving and loading work.
Sound was checked with `--wav`: video sound and menu music match
ffmpeg's decodes of the same files. The owner heard sound,
music and videos on a real device. **Not tested:** keyboard input
(implemented: virtual keys, `WM_CHAR`), a windowed run into the map.
Linux x86-64 (2026-12-07): both builds link and run headless into a free
game; the owner ran the TinyCC build there in a window.

Milestones 1 to 3 of `docs/roadmap.md` are done; milestone 4 (input and
the menus) is nearly done.

## Git: what is committed

Everything is committed and pushed to `main`: milestone 1 in `b3f4466`,
milestones 2 and 3 (up to the main menu) in `8b95617`, the SDL3 header
fallback for Linux in `e3205eb`, mouse and keyboard input in `a8ad77c`.
the map start (patches, recompiler fixes) in `92bf4b9`. Later work is
committed only if the owner asked for it after this was written: check
`git status`. Commit only when
the owner asks; one-line message, no body, no trailers.

## Setting up a machine

1. Clone `git@github.com:fthomys/ReSettlered4.git`.
2. Windows: MSYS2 with, in the UCRT64 shell,
   `pacman -S --needed make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-python`.
   Linux: gcc or clang, make, SDL3 3.4.20 or newer, Python 3. The
   development package is optional: without it the build uses the
   headers in `third_party/SDL3` and the installed `libSDL3.so.0`.
   Recompiler and runtime compile there; never linked or run.
3. For analysis scripts: `pip install pefile capstone pillow` (Pillow
   turns the BMP screenshots into PNG for viewing).
4. Link the installed GOG game as `orig` in the checkout:
   `New-Item -ItemType Junction -Path orig -Target "C:\GOG Games\Settlers 4 Gold"`
   (Windows; remove only with `cmd /c rmdir orig`) or
   `ln -s /path/to/settlers4 orig`.
5. Copy `.claude/memory/*` into Claude Code's memory folder for the
   checkout (`~/.claude/projects/<path>/memory/`), and copy back what
   changed before committing.
6. `make` (from another Windows shell:
   `MSYSTEM=UCRT64 /c/msys64/usr/bin/bash.exe -lc "cd /c/path/to/checkout && make"`).
   It uses every core unless `-j` is given (GNU Make 4.4; older versions
   need `-j`). A full build takes about 3 minutes on 16 cores: the
   recompiler writes `gen/` in about 6 seconds, gcc compiles its 200 files
   in about 1.5 minutes, and GNU ld links the 200 MB program (with debug
   information) in about 75 seconds. `make clean` is rarely needed: make
   rebuilds what changed.

## Running and testing

```
build/resettlered4 -g orig --user-dir SCRATCH/user                     # window, play
build/resettlered4 -g orig --headless --user-dir SCRATCH/user \
    --exit-after 25000 --screenshot SCRATCH/shot.bmp > SCRATCH/run.log 2>&1
```

- The menu is up after about 15 to 20 seconds headless; 25000 ms is a
  safe `--exit-after` for a screenshot of it.
- `-v` logs every native call with its caller. Use it to find the next
  stop, but not for long runs: the main loop writes hundreds of MB per
  minute (`timeGetTime`, `PeekMessageA` every frame). Without
  `--exit-after` a run never ends on its own now.
- `SCRATCH` is a scratch folder outside the checkout. Never the owner's
  real data, never the game folder. Screenshots show game artwork: look
  at them, never commit them.
- A helper used so far (keep it in the scratch folder, not the repo):

  ```
  make 2>&1 | grep -E 'error|warning'
  build/resettlered4.exe -g orig ${HEADLESS---headless} --user-dir $S/user \
      --screenshot $S/shot.bmp --exit-after ${1:-20000} $V > $S/run.log 2>&1
  tail -20 $S/run.log
  ```

  For the next stop: run with `V=-v` and without `--exit-after`, then
  `grep -v 'Heap\|CriticalSection\|MultiByte\|LCMap\|WideChar\|Interlocked\|TlsGetValue\|LastError\|ReadFile\|SetFilePointer\|timeGetTime\|GetTickCount\|QueryPerformanceCounter' run.log | tail`.
- BMP to PNG for viewing:
  `python -c "from PIL import Image; Image.open('shot.bmp').save('shot.png')"`.

## How to work a stop

The runtime stops loudly at the first thing it cannot do
(`docs/development.md`, When it stops). The loop that got the game this
far:

1. Run with `-v`, read the stop and the guest call stack.
2. Look at the caller in the generated code: every instruction is a
   comment above its C statement. Find it with
   `grep -l "/\* 18c10369:" gen/*.c`, then read the lines around it
   (`grep "/\*"` gives the disassembly only). Strings and tables come
   from the PE file with `pefile` (`pe.get_memory_mapped_image()`, base
   from the module table in `docs/coverage.md`).
3. Find out what the game expects, write it into `docs/game-notes.md`
   with addresses, then implement exactly that in `runtime/win32/`.
   Unknown flags or modes stop with `fatal()` instead of being guessed.
4. The function containing an address: the nearest entry below it in
   `gen/functable.c` (the `_orig` function a `code_NNN.c` shows around an
   address can be a different one).
5. Class names: a vtable's slot -1 points to the complete object locator,
   +12 of that to the type descriptor, +8 of that to the name
   (`.?AVCStateSlideshow@@`).

## Pitfalls learned

- A native function that calls guest code uses `guest_call()`; if it
  returns false an exception unwound past us and the native must return
  at once, without `RET_STD`.
- `RET_STD` does not return: write `return;` after it on early exits.
- Native function arguments: `ARG(0)` is the first, at `ESP+4`.
- COM objects: guest memory `[vtable][host index]`, `COM_INDEX(obj)`;
  vtables from `com_vtable(dll, iface, method names)` in public header
  order. An unimplemented method stops with `Iface::Method`.
- The Bash tool eats backslashes in heredocs and inline Python
  (`\n` in C strings, `\\` in paths). Edit text with backslashes through
  the Edit or Write tools only.
- Module names: `same_module()` in `loader.c` takes the base name after
  `/` or `\`; the game passes full Windows paths to `LoadLibraryA`.
- Code page: GDI text maps Windows-1252; elsewhere 0x80 to 0x9f are
  still treated as Latin-1.
- The recompiler reruns when the sources of `recomp/`, Capstone or
  `config/*.json` change, not when only its binary is rebuilt (after
  `make clean`); `make` then rebuilds only the generated files whose text
  changed. Generated objects are written under a temporary name first, so
  a build stopped with Ctrl+C leaves no empty object that breaks the link.

## What exists (runtime map)

| File | What |
|---|---|
| `runtime/main.c` | options (`-g`, `--user-dir`, `--headless`, `--log`, `--screenshot`, `--exit-after`, `-v`), start |
| `runtime/loader.c` | maps and binds modules, `DllMain` order, on-demand `LoadLibraryA`, resources |
| `runtime/video.c` | SDL3 window, present RGB565, mouse events, cursor, screenshot, `--exit-after` |
| `runtime/vfs.c` | `C:\Settlers4` mapped to game folder (read) and user folder (write) |
| `runtime/win32/kernel32.c` | files, file mappings (read-only copies), heaps, Global memory, modules, locale, profile strings |
| `runtime/win32/window.c` | classes, windows, message queue, timers, mouse and cursor functions |
| `runtime/win32/user32.c` | wsprintf, MessageBox, icons, cursors, `LoadBitmapA`, `LoadImageA` |
| `runtime/win32/gdi32.c` | bitmaps, DCs (memory, surface, window), `BitBlt`, fonts and text; also `GetDC`, `ReleaseDC`, `DrawTextA` |
| `runtime/win32/com.c` | COM objects in guest memory |
| `runtime/win32/ddraw.c` | DirectDraw 7: surfaces, flip chains, blits, color keys, clipper, caps, display modes, surface DCs |
| `runtime/win32/d3d.c` | Direct3D 7 HAL device: caps and texture formats for the capability check; draws nothing |
| `runtime/win32/dsound.c` | DirectSound in software: buffers in guest memory, mixed on SDL's audio thread |
| `runtime/audio.c` | the SDL audio stream (48 kHz stereo float), `audio_lock`, `--wav` |
| `runtime/thread.c` | cooperative guest threads |
| `runtime/win32/seh.c`, `advapi32.c`, `dbghelp.c`, `version.c`, `winmm.c`, `native.c` | SEH, registry in memory, debug help, version resources, timers, export tables |
| `tools/bin2c.c` | builds the two Liberation Sans faces into the program |

Recompiler changes so far: `"on_demand": true` per module in
`config/modules.json` (`ModuleInfo.on_demand`); `wait` accepted next to
x87 code (`looks_junk` in `recomp/an.c`); MSVCRT `memcpy` tail table
targets in `config/msvcrt-6.00.8797.json` `extra_entries`; data pointers
into known code of S4_Main become entries only on 16-byte boundaries;
flags live across a jump into another function (`entrylive_arr` in
`recomp/codegen.c`). The last two fixed a real bug: the string fragment
"ATE" (0x00455441) had split `f_00455420` between `cmp` and `jae`, the
`cmp` was dropped, and the game said "No more settler allowed!" and
crashed while loading the map. For sound: `RaiseException` is no longer
treated as noreturn (it returns when a handler continues); `wait` and
`xlatb` are accepted a few instructions after x87 code; `femms` is no
longer junk (3DNow! paths in `mp3dec.asi`, never run); `cs:` on a memory
operand inside the image is accepted (Miles' mixer call table).

Patches: `runtime/mod.h`, `mod.c`, `settings.c`, `patchlist.h`,
`patches/s4/render.c`, addresses in `patches/s4/gog/addr.h` (see
`docs/architecture.md`, Patches). A temporary debug patch (a `.c` file
in `patches/s4/` with `MOD_REPLACE` around a game function that logs
registers and memory) is a quick way to look inside the game; delete it
afterwards.

## Key facts about the game (details in docs/game-notes.md)

- Main loop: `WinMain` calls `f_004eab90` per frame (0x582dfa). It takes
  the next screen from the queue at 0x7b93cc. First screen
  `CStateSlideshow` (vtable 0x5da3b0, `upsell0..9.bmp`, none in GOG),
  then the main menu (`StateMainMenu.cpp`, vtable not looked up yet).
- Render flags passed to `InitEngine`: 0x7b939c (bit 0
  LandscapeHardware, bit 1 ObjectHardware, bit 4 PureSoftwareMode, bit 5
  ForceBlit). This is where the software-rendering patch will act.
- GfxEngine's capability check `f_18c01000` must pass even in software
  mode; its requirements are listed in game-notes (Graphics start).
- Language: the locale picks it first (`f_005825a0`, `GetLocaleInfoA` at
  0x582791), then `f_004ec0d0` reloads the texts with `Language` from
  `Config/MiscData1.cfg` (GOG ships 0, English), which decides; GuiEngine2
  picks its charset from it (game-notes, Language). The `game_language`
  patch writes the user folder's copy of that file.
- GuiEngine2 fonts: 19 Arial entries, table 0x18809962..0x18809f9e,
  all `ANTIALIASED_QUALITY`.
- Miles: plugins `mp3dec.asi`, `mssv12.asi`, `mssv29.asi` loaded by
  `LoadLibraryA` at 0x2112599a; `DirectSoundCreate` at 0x2111114c;
  mixer thread at 0x211015b0, a 50 ms thread timer, a stream thread at
  0x2111c5d0 (details in game-notes, Sound start).
- The game believes it is installed in `C:\Settlers4` and runs in
  `C:\Settlers4\Exe`.

## Next, in order

The owner's order (see `docs/roadmap.md`, milestones 4 to 11): first the
bugs that keep the game from being playable, then a TinyCC measurement
for the compiler decision, then threads and sound.

1. Saving and loading: **fixed** (MSVCRT's `memmove` negative jump
   table, calls to noreturn import thunks). Test chains in
   `docs/development.md`.
2. Campaigns said "reinstall the game" (owner's report): **fixed**. The
   owner runs `make run`, which gave no `--user-dir`; the campaign start
   copies `Gfx\35.*` to `Gfx\1.*` and failed without a user folder. A
   windowed run without `--user-dir` now uses the system's per-user
   folder (`%APPDATA%\ReSettlered4`). Waiting for the owner's test (not
   testable here without touching the owner's real data).
3. The other menu screens, a campaign mission to its end, keyboard in a
   game.
4. Language: **found and switchable**. The copy's `MiscData1.cfg`
   decides (GOG: English); `game_language` (`patches/s4/language.c`)
   chooses another of the copy's languages, and the runtime reads text in
   the code page of the font's charset (1250 for Polish, Czech,
   Hungarian). The launcher's Settings choose it (Game language: As
   installed or any of the copy's languages that work); the main page's
   logo follows.
5. **TinyCC measurement: done**, see `docs/roadmap.md` milestone 5:
   4 s to compile, rendering 4.3 times slower than gcc (50 ms against
   11.8 ms a frame at 1280x1024). `make tcc` builds
   `build/resettlered4-tcc` (`runtime/module_tcc.c`). Owner's decision:
   releases start with TinyCC and build the fast version with a bundled
   optimising compiler in the background, cached (roadmap 5 and 10; final choice after the hardware renderer). Keep
   `make tcc` building: runtime and patches must compile with both.
   Since 2026-12-06 `make tcc` is the program for players: it translates
   the game itself (docs/launcher.md, step 1).
   Then measured: the time is GfxEngine's software renderer. gcc 75 fps,
   TinyCC 14, hybrid (GfxEngine by gcc, rest TinyCC) 51 fps at 13 s of
   gcc. On a laptop with the GPU path (2026-12-07,
   `docs/tests/performance.md`): TinyCC 25 to 30 fps, gcc 370 to 840;
   half of TinyCC's time is Miles' MP3 decoder, even with the music off
   (on the desktop 4 to 11 %; with TinyCC's helpers as macros 44 fps on
   Windows, 2026-12-07). Proposal to the owner: compile only hot code (GfxEngine plus a
   "hot list" of S4_Main functions in the config) optimised, the rest with
   TinyCC. The experiment's pieces were in the scratch folder only:
   `module_tcc.c` skipped the GfxEngine files and `tcc_add_symbol`-ed
   their 435 functions from gcc objects linked into the program; calls
   between modules go through the function table, so that is enough.
6. **Sound: done.** DirectSound on SDL
   audio, Miles' threads, music, Bink videos with sound. Frame rate
   unchanged (about 70 fps at 1280x1024 in a game). Left: campaign
   videos not tried. The owner heard it on a real device; the volume
   sliders work but react late (roadmap, Known gaps).

Now: the hardware renderer (roadmap 7, the game's Direct3D 7 path on the
graphics card, for 120 to 144 Hz), with SDL_GPU (owner's decision,
2026-12-06). The free game is drawn by the card (Direct3D 12 on this
machine) at about 120 fps at 1280x1024 headless, screenshots look right
(`docs/architecture.md`, the DirectDraw and Direct3D paragraphs;
`runtime/gpu.c`). Since the owner's decision (2026-12-06) this is the
default: `software_render` is off, and without a card SDL_GPU can use
the runtime falls back to the software path by itself (`render_on_gpu`
in `runtime/gpu.c`, logged); the window's renderer is the plain SDL one
on the software path. The in-game
graphics options work on both paths: the crash the owner saw there was
the game passing a stale window handle (event 0x11, docs/game-notes.md,
Graphics options), and a hardware landscape with software objects now
takes the render surface back from the card on `Lock`. The statistics
screen needed `LineDDA`. Not tested: a
Metal. Tested on the GPU path: a window with Direct3D 12 and with
Vulkan (`SDL_GPU_DRIVER=vulkan`, windows only; headless has no Vulkan),
scrolling (needed a self blit on the card), the small view's zoom, the
first Roman mission. Window tests while the owner uses the main monitor:
`--display 2` with `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0` in the environment
and only `--click`/`--drag`, never SendInput (it takes the real pointer
on any monitor); the runtime no longer warps the pointer without the
input focus. TinyCC on the GPU path gives only about 20 fps headless
(gcc about 120), so a hybrid or the background build is needed.

Now (owner, 2026-12-06): the launcher and the installer, pulled forward
like ReSettlered II's, in the look of Siedler IV; plan, decisions and
state in docs/launcher.md. Done: step 1, the program translates the copy
itself; step 2, the launcher window (runtime/launcher.c, ui.c; logo and
icons with IV from tools/logo.py), whose pages are the game's own menus
read from the player's copy once the folder is known (runtime/s4pics.c;
formats, picture numbers and positions in docs/game-notes.md, Menu
pictures; found with a temporary write trap on the GUI surface, now
removed). Next: step 3, the Windows installer
(Inno Setup like ReSettlered II's packaging/windows/installer.iss, with
the pictures tools/logo.py already writes) and a zip, then CI. Saved
games already go to the user folder (SDL_GetPrefPath: %APPDATA%,
Application Support, ~/.local/share), as the owner asked again. Later,
optional: the GOG offline installer as a source, unpacked with
innoextract (owner's wish). Since then the windows above the pages are
the game's parchment scroll (pictures 214, 216, 215), the version line
sits where the game writes its copyright, in its yellow, with system,
architecture, revision and edition, and the comments of the launcher
files are cut to the facts. Before the copy is known, the first start's
window and all windows are a parchment scroll drawn in code in the
game's shapes and sizes (runtime/drawn.c), on a calmer rock. Since 2026-12-07 the game language is a
launcher setting (the GOG copy's `MiscData1.cfg` says English, which is
why the menus came up English; `game_language` patch, code pages 1250 and
1251 in GDI). The comments of runtime/, recomp/, patches/ and tools/ are
cut to the facts too (2026-12-07; objdump of every object the same but
for the `__LINE__` the patch macros pass). The Windows package, zip and installer
exist (`make dist`, `packaging/windows/installer.iss`; GPL 3 or later,
owner 2026-12-07; docs/launcher.md step 3). The CI builds them on every push
(`.github/workflows/build.yml`: Windows installer and zip, Linux tar.gz,
the pre-release "nightly", releases for tags v*). Next, the owner's go
(2026-12-07, docs/roadmap.md milestone 5): the hot parts compiled once by
a shipped gcc in the launcher's visible translation step, the rest with
TinyCC, no compiler while playing. The decoder question is answered
(docs/tests/performance.md, Desktop): 4 to 11 % on the desktop, not half;
`MusicEnabled = 0` only mutes the stream; TinyCC's helpers as macros made
the TinyCC build 75 % faster on Windows (25 to 44 fps in a game). `fpreg`
is `double` on every host now (owner, 2026-12-07; Linux 30 to 37 fps).
Open: the laptop run again with the new build. The hot list is done
(docs/tests/performance.md, The hot list): `"hot"` in the configs,
`gen/hot/`, the module loaded by `module_tcc.c`, `tools/hot-module.sh`
to build it by hand; the mix runs the GPU path as fast as gcc. The
program builds the module itself (`module_build_hot` in module_tcc.c,
three quarters of the cores) with the gcc in `gcc/` beside it, in the
launcher's translation step with a bar; `tools/gcc-bundle.sh` puts
that gcc together (55 MB). The owner chose gcc in the package
(2026-12-07). Next: `tools/package.sh` and the CI with `gcc/` (Linux:
the runner's gcc with its libraries, never run yet), then the installer
test and antivirus reactions. The log has levels as in ReSettlered II
(the launcher's Settings, `-v`). Open: the software renderer's mix 15 %
behind gcc; WSL's lavapipe crashing at about 55 fps. Later: updates, maybe an in-game language choice as
a patch, experimental Android.

The map that "no longer scrolled" (owner, 2026-12-06)
was the original's rule: with BorderScroll on in the options and the
game fullscreen, right-button dragging is off (docs/game-notes.md,
Scrolling). Reproduced in a window with real input sent by SendInput
(a PowerShell script in the session scratchpad: start the game, wait for
the map, find its window by process, click to focus, drag; the INPUT
struct is 40 bytes on x64) and with a copy of the owner's settings; fixed
by the `drag_scroll` patch on a new patch hook (`MOD_HOOK`, config
`"hooks"`, docs/architecture.md, Patches), owner's decision. `--drag`
tests dragging headless. Then, by the owner's wish (ReSettlered II is the
model), `drag_board`: the right button grabs the map, the pointer moves
along and stays where it was let go; checked in a window with real input
and the owner's settings (pointer and map both moved 180 pixels). Then, by the owner's order: a whole game,
ReSettlered features (Patches page, camera patch like ReSettlered II's),
releases with a launcher, Android, maybe multiplayer.

## Known gaps

- Before `software_render` was rebuilt on `InitEngine` (after 806ceb0),
  the patch let the game save `LandscapeHardware = 0` and
  `ObjectHardware = 0` into the user folder's `Config/GameSettings.cfg`.
  Players who ran those builds have 0 there; it matters once the
  hardware renderer exists (set them back to 1 in the file or the
  options).
- A fresh user folder gets `LandscapeHardware = 1` and
  `ObjectHardware = 0` when the game folder has no
  `Config/GameSettings.cfg` (seen 2026-12-07): the mode that reads the
  surface back from the card every frame, 3 to 4 fps on a laptop with
  TinyCC (`docs/tests/performance.md`).

- Coverage below 90%: `MapAccess.dll` 51%, `SaveGameAccess.dll` 49%,
  `S4_BBGCClient.dll` 79%, `EconomyAI.dll` 84%
  (full table in `docs/coverage.md`).
- Direct3D draws nothing; any drawing method stops with its name.
- Keyboard untested. No microphone (voice chat reports no device).
- `Gfx\0.p24` (the 4444 palette) is missing in the GOG copy; the game
  logs it and goes on.

## Open questions for the owner

- Later, not now: releases like ReSettlered II's, with a launcher that
  runs the recompiler and libtcc on the player's machine, since nothing
  derived from the game may be distributed. Estimated a few days: the
  generated code uses only `__builtin_expect`, `__builtin_parity`, one
  weak alias and `aligned`/`format` attributes, which TinyCC handles or
  can do without; ReSettlered II's `module_tcc.c`, launcher and install
  code can be followed. The open risk is speed: TinyCC does not optimise,
  and Settlers IV's software renderer is translated code. Measure the
  frame time with a TinyCC build before deciding. TinyCC could also cut
  the development build time (a clean build takes minutes, nearly all of
  it compiling `gen/`, about 88 MB of C in 207 files).

- Readable names in the generated code: demangled DLL exports, RTTI class
  names for vtable functions, import thunk names, and a names list per
  config, as comments or aliases next to `f_XXXXXXXX` (not decided).

## Decisions on record

- The recompiler is C with Capstone, the build is Make.
- `MSVCRT`, `MSVCP60` and `MSVCIRT` are translated, not replaced.
- Miles and Bink are translated too, plugins included.
- Windows and Linux first, then macOS; Android only when the owner asks.
- Patches and mods must stay possible: every function has a weak alias.
- Text: bundled Liberation Sans for Arial, rendered with stb_truetype,
  the same on every OS.
- Sound: cooperative guest threads, DirectSound mixed in software on
  SDL audio. The game does not touch the Windows mixer (system volume).
- Rendering: the game's software path first, through a switchable patch;
  an own Direct3D 7 rasterizer may follow.
- Language: the copy's own unless the player chooses another of the
  copy's languages (owner, 2026-12-07: its own setting in the launcher,
  apart from the launcher's language; every language of the copy that
  works, in its own name).
