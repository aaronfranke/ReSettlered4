# Roadmap

Milestones in order. Each ends with the game getting further than before
and the docs saying how far. `docs/open.md` lists every point of them as
a checklist.

## 1. Headless start: done

The recompiler translates `S4_Main.exe`, `MSVCRT.DLL` and `MSVCP60.DLL`.
The runtime loads them, runs the DLL entry points and the executable's
start-up, and stops at the first missing piece. Reached: `WinMain`'s
single-instance check, version check, folder checks, and the attempt to
read `Version.txt`, which throws a `CBBFileException` from
`BB_Support.dll` (`docs/game-notes.md`, Start-up).

## 2. Exceptions and the game's DLLs: done

- The game's own DLLs are translated (`BB_Support`, `EventEngine`,
  `GfxEngine`, `GuiEngine2`, `SoundEngine`, `VideoEngine`, `MapAccess`,
  `EconomyAI`, `MapGenerator`, `S4_BBGCClient`), with `MSVCIRT`, Miles
  and Bink: 16 modules, no untranslated instructions left.
- SEH: `RaiseException` walks the `fs:[0]` chain, `RtlUnwind` unwinds,
  and C++ `throw`/`catch` works through the translated MSVCRT.
- Registry (`ADVAPI32`): the GOG install's keys, in memory.
- MMX and the CPU check, the language selection, the configuration files.

Reached: `WinMain` runs through its start-up (`docs/game-notes.md`,
Start-up, steps 1 to 13) and creates its window.

## 3. A window: done

`USER32`'s window model, DirectDraw 7 in software with an SDL3 window, a
Direct3D 7 device that passes GfxEngine's capability check, `GDI32`
bitmaps, DCs and text (Liberation Sans for Arial), read-only file
mappings, the Miles plugins and the game's other DLLs loaded on demand.

Reached: the game runs its start-up, sound start,
loads its graphics and shows the main menu, rendered frame after frame
in its main loop (`docs/game-notes.md`, Start-up, steps 1 to 16).

## 4. Playable single player: in progress

Done: mouse and keyboard reach the game's window; right-button scrolling
as in the original; the patch infrastructure and the switchable
software-rendering patch; a free game starts from the menus and is
playable (tested by the owner). Later: patch hooks inside functions
(`MOD_HOOK`, config `"hooks"`) and the `drag_scroll` patch, since the
game turns right-button dragging off in fullscreen when border scrolling
is on, and the runtime's window counts as fullscreen.

Done since: saving and loading (fixed by two analysis fixes, see
`docs/architecture.md`); the first missions of the peoples' campaigns,
the Add On and the Mission CD start (tested with `--click`).

Next, in this order:
1. The "reinstall the game" message the owner saw on a campaign: gone
   since the user folder takes what the game writes; the owner confirmed
   it (2026-12-07).
2. The other menu screens (options, statistics, the end of a game), a
   campaign mission played to its end.
3. Language: done differently (owner, 2026-12-07). The copy's
   `Config/MiscData1.cfg` decides it (GOG ships English, which is why the
   menu was English); the launcher's setting chooses another of the
   copy's languages (`game_language`).
4. Keyboard tested in a game (shortcuts, typing a name).

Reached when: a free game and a campaign mission can be started, saved,
loaded and finished without a stop.

## 5. The compiler decision (TinyCC or not)

Releases must not contain anything made from the game, so the player's
machine has to translate and compile it, as ReSettlered II does with
the recompiler and libtcc in its launcher. TinyCC compiles in seconds but
does not optimise; Settlers IV draws everything with its own software
renderer in translated code, at up to 1280x1024 and more.

Measured (`make tcc`, December 2026): TinyCC compiles all of `gen/`
(88 MB of C) in about 4 seconds at start, and the game runs the same
with it. Drawing a frame of the free game "Aeneas" at 1280x1024
(`IGfxEngine::RenderFrame`, 0x18c055c0) takes about 11.8 ms with gcc
(`-O1`) and about 50 ms with TinyCC: 4.3 times slower, at most about 20
frames per second on a fast desktop, before the simulation.

Portability: ReSettlered II (the sister project, `../ReSettlered`,
`docs/launcher.md`) ships the same scheme with libtcc on Linux, Windows,
Android and macOS ARM64 (built by its CI for macOS arm64 and x86-64), and
measured TinyCC at about half of clang `-O2`'s speed on an Apple M4. Two
of its findings apply here: TinyCC does not inline `static inline`
functions, so every `RD`/`WD` was a call (macros under `__TINYC__` since
2026-12-07, below), and TinyCC's ARM64 assembler has no `.incbin`. On
ARM there is no 80-bit `long double`; `fpreg` is `double` on every host
(`runtime/cpu.h`, owner, 2026-12-07), where ReSettlered II keeps
`long double` on x86-64 Linux.

Measured further (`--profile`, `--fps`, same map, same machine): in the
gcc build 83% of the game's time goes to `GfxEngine.dll`'s software
renderer, two thirds of it to three functions (0x18c17350, 0x18c1d060,
0x18c2f639); S4_Main takes under 5%. Frames per second at 1280x1024:
gcc about 75, TinyCC about 14, and a hybrid with only GfxEngine's code
(4.8 MB of 89 MB, about 13 s at `-O1`) compiled by gcc and the rest by
TinyCC about 51. A hybrid that also takes the few dozen hot S4_Main
functions from a list (0x426d90, 0x402dd0, 0x586160, 0x5194b0, ...)
should come close to gcc at a similar compile time. A full `-O1` build of
`gen/` costs about 5.5 minutes of CPU time (under a minute on 16
threads, 1.5 to 2 minutes on 4 cores); the largest file alone 11 s.

Owner's first decision (replaced on 2026-12-07, below): the launcher
starts the game at once with TinyCC, and an optimising compiler shipped
with it (clang or gcc) builds the fast version in the background, once per game version, cached in the user
folder; later starts use the fast version. So the runtime and the
patches must keep compiling with both TinyCC and gcc/clang (the `make
tcc` build checks that). The final choice waits for the hardware
renderer (milestone 7): with it the expensive pixel work moves to the
graphics card, and TinyCC or a small hybrid may be enough. Built with
milestone 10.

Measured with the hardware renderer (2026-12-06, headless, "Aeneas" at
1280x1024): TinyCC alone about 20 frames per second, gcc about 120. The
card took the pixel work, but TinyCC's code is still far too slow on its
own; the hybrid or the background build stays necessary.

Profiled on a laptop (2026-12-07, `docs/tests/performance.md`): on the
GPU path at 800x600 TinyCC gives 25 to 30 fps and gcc 370 to 840. Half of
TinyCC's time goes to Miles' MP3 decoder `mp3dec.asi` (2.4 % with gcc),
37 % to GfxEngine; `MusicEnabled = 0` does not stop the decoding.

Followed up on the desktop (2026-12-07, `docs/tests/performance.md`):
the decoder takes 4 to 11 % of TinyCC's time there, on Windows and on
Linux, so the laptop's 50 % is not reproduced; `MusicEnabled = 0` only
mutes the music stream (`docs/game-notes.md`). The memory, stack and x87
helpers are macros for TinyCC now: a free game at 1280x1024 runs at 44
instead of 25 fps on Windows and 30 instead of 23 on Linux (gcc: 125).
On Linux, `fpreg` as `double` instead of `long double` gives 37 fps
together with the macros; the owner chose `double` for every host.

The hot list (2026-12-07, `docs/tests/performance.md`): 175 functions
from three profiles plus 64 they jump into, compiled by gcc into a
module the TinyCC program loads (`gen/hot/`, docs/architecture.md,
Start). Free game with scrolling at 1280x1024: TinyCC 45 to 51 fps, the
mix 117 to 146, gcc 115 to 156; software renderer 14, 50 to 60 and 59 to
70; gcc needs 6 to 7 s for the module. The owner chose to ship gcc in
the package (2026-12-07; 23 MB zipped on Windows). The program builds
the module in the launcher's translation step with a bar. The Windows
and Linux packaging scripts now include `gcc/`. The Linux package was
tested locally headless, including reuse of `hot.so` on restart.

Owner's decision (2026-12-07), replacing the background build: no
compiler runs while the game is played. At the first start and after an
update, the launcher's visible step "the game is being translated" (progress
bar and a line on what runs, as in ReSettlered II) translates the game and
then compiles the hot parts with a shipped gcc at -O1 on about 75 % of the
cores, so the PC stays responsive; the result is cached in the data folder.
The cold rest is compiled with TinyCC (today at every start, 2 to 3 s;
whether TinyCC's output can be cached too is to be checked). The hot parts
are measured with the profiler, not guessed, and listed per game version in
the config; without a list or without gcc everything runs on TinyCC as
today. A wait of about a minute is acceptable. gcc ships with every desktop
build, Windows and Linux (a normal Linux system has none): in the package,
or downloaded by the launcher into the data folder after asking ("faster
with this package, download it?"), never from the system's packages.
Package size grows by an estimated 50 to 100 MB (not measured); the owner
accepts it. Antivirus programs reacting to a freshly compiled module in the
data folder must be tested. Android may start experimentally (as in
ReSettlered II, which uses TinyCC only). Order: first why `mp3dec.asi`
takes half of TinyCC's time, then the profile and the hot list with
measurements (TinyCC alone, the mix, all gcc), then gcc in the package and
the launcher's step. The packaging changes are ready for a CI run and an
installer test on Windows (`docs/open.md`).

## 6. Sound, music and video: done

1. Cooperative guest threads (owner's decision): own CPU state and guest
   stack per thread, switched where Windows would block or wait. Done
   (`runtime/thread.c`).
2. DirectSound on SDL audio (`runtime/win32/dsound.c`, `runtime/audio.c`).
   Done: Miles mixes effects and music into it from its own thread.
3. Music: `mp3dec.asi` through Miles. Done: the menu music matches
   ffmpeg's decode of the same file (correlation 1.0000).
4. Bink videos (`VideoEngine.dll`, `binkw32.dll`): done for the logos and
   the intro; their sound matches ffmpeg's decode (correlation 0.9996).
   Campaign videos not tried yet.

The owner heard it on a real device, and the volume sliders work
although the game finds no Windows mixer (`docs/game-notes.md`, Sound
start); they react late.

## 7. Hardware renderer

The game's own Direct3D 7 path (hardware landscape and objects, 4444
textures, alpha blending) implemented natively on the graphics card,
probably with SDL_GPU, switchable against the software path (the
`software_render` patch then off by default). Owner's goal: 120 to 144
frames per second at modern resolutions. The software renderer cannot
get there: it costs per pixel (gcc about 75 fps at 1280x1024, so about
45 to 50 at 1920x1080 and 25 at 2560x1440), while the game itself has no
frame limit (it draws as many frames as fit between its simulation ticks,
loop at 0x4c5731) and S4_Main takes under 5% of the time. To check: does
the game draw settlers between ticks, or does a higher frame rate only
smooth scrolling?

Done: texture and z-buffer surfaces with their own 16-bit formats, the
device's state (viewport, render states, stage states, textures, scenes)
and `Load`; with `software_render` off, GfxEngine finishes its hardware
init and reaches its first `DrawPrimitive`. What it uses then is short
(`docs/game-notes.md`, The hardware path in use): textured, transformed
triangle lists, alpha blending, no z-buffer, and plain blits of the
panels onto a back buffer it never locks.

Done too: the backend (`runtime/gpu.c`, SDL_GPU). With `--set
software_render=0` a free game on "Aeneas" is drawn by the graphics card
(Direct3D 12 here), looks right in screenshots, and runs at about 120
frames per second at 1280x1024 headless (the software path: about 70).
Switching the engines in the in-game options works on both paths
(tested headless: software, back to hardware, objects back to hardware;
the mix of hardware landscape and software objects takes the surface
back from the card every frame, about 30 fps). Tested since
(2026-12-06): in a window with Direct3D 12 (about 95 fps at 1280x1024)
and with Vulkan (about 100), scrolling (GfxEngine copies its scene onto
itself, now done through a temporary texture), the zoom of the small
view, the first Roman mission (about 250 fps headless). Not tested:
Metal (needs a Mac). Owner's decision (2026-12-06): the card is the
default, `software_render` off, with a fallback to the software path
when SDL_GPU finds no usable card. Done.

## 8. A whole game

All campaigns and the mission CD and add-on content, long games without
a stop, performance on a full map, the editor if the owner wants it.

## 9. ReSettlered features

Like ReSettlered II: a Patches page in the main menu where every patch is
switched, and comfort patches on top of the original, each off-able:
- camera scrolling as in ReSettlered II's camera patch: grabbing the map
  with the right button is done (`drag_board`); keyboard scrolling and
  the middle button are not;
- `skip_intro` skips all three startup videos (both logos and the
  opening cinematic). Enable it on the launcher's Patches page;
- `no_render_mix` (always on): objects on the card whenever the landscape is;
  the game's own default for a fresh install is the mix, which reads
  every frame back from the card (5 against about 370 fps on the laptop);
- modern resolutions and window modes: the game offers only its five
  16-bit modes up to 1280x1024 (GfxEngine's mode callback at 0x18c100a0
  looks for exactly these), so 1920x1080 and more need a patch to the
  mode lists; with the graphics card drawing, a larger picture costs
  little;
- more as the owner decides.

## 10. Releases and ports

Pulled forward by the owner (2026-12-06), before milestones 8 and 9; the
plan, the decisions and the state are in `docs/launcher.md`. Done: the
program translates the player's copy itself, and its launcher window in
the look of Siedler IV (first start, main page, settings, patches,
tools, the game as a child process), the Windows installer, zip,
Linux AppImage and tar.gz (arm64 too since 2026-12-08), the CI with a nightly pre-release (2026-12-07), GCC
bundling in the Windows and Linux package scripts, and GOG's offline
installer as a source, unpacked by the launcher itself (2026-12-08).

The launcher (choose the game folder, translate and compile on the
player's machine, start), Linux and macOS builds and their packaging,
following ReSettlered II's `docs/launcher.md`. Compiling as decided in
milestone 5 on 2026-12-07: the hot functions by the gcc in the package in
the launcher's translation step, the rest by TinyCC at start.

Much later: Android, as ReSettlered II does it (`../ReSettlered`,
`android/`, `docs/android.md`: libtcc on arm64, `fpreg` as `double`).
Android comes before multiplayer (owner, 2026-12-06).

## 11. Multiplayer (later, optional, after Android)

LAN games over the game's own Winsock code, if the owner wants them.

## Known gaps

- 9.7% of `S4_Main.exe`'s code bytes are not reached by the analysis,
  and about half of `MapAccess.dll`'s (coverage per module in
  `docs/coverage.md`). Some is data in `.text`, some unreferenced
  functions; `gen/analysis.log` lists the gaps.
- Code page 1252 is treated as Latin-1 (0x80 to 0x9f differ), except in
  GDI text.
- Microphone input (multiplayer voice chat) reports no device.
- The volume sliders in the options work but react late (owner,
  2026-12-06). Not looked into; a guess is that Miles mixes far ahead
  into its 0.78 s secondary buffer, which a frame rate change would not
  fix.
- The Direct3D 7 path on the graphics card is tested headless on one
  map only (milestone 7).
- The FPU's precision control is not modelled; the game runs at 24 bits
  (`docs/game-notes.md`, FPU mode).
- On the software renderer the hot module's mix stays about 15 % behind
  gcc throughout (`docs/tests/performance.md`, The hot list).
