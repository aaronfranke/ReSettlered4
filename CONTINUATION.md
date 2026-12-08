# Continuation

Where the work stands and everything needed to pick it up on another
machine or with another agent. Read `CLAUDE.md` first (the rules), then
this file, then `docs/open.md` (the checklist of everything open),
`docs/roadmap.md`, `docs/architecture.md` and `docs/game-notes.md`.

## State (2026-12-08)

ReSettlered IV runs Die Siedler IV Gold (GOG, `S4_Main.exe` 2.50.1516)
natively. All 22 modules are translated; menus, free games, campaign
missions, saving and loading, sound, music and the videos work, drawn
by the graphics card through SDL_GPU with the game's software renderer
as the fallback. The owner plays it on Windows and has run the TinyCC
build on a Linux laptop.

The program for players is `make tcc`'s `build/resettlered4-tcc`. Its
launcher window looks like Siedler IV. At the first start, and after an
update, it translates the player's copy into `gen/` in the data folder.
The gcc beside it then compiles the 239 hot functions into
`gen/hot/hot.dll` (or `hot.so`), which takes 6 to 9 s and shows a
progress bar. TinyCC compiles the rest at every start, in about 5 s.

A free game at 1280x1024 then runs at 117 to 146 fps. For comparison:
115 to 156 with gcc throughout, 45 to 51 with TinyCC alone
(`docs/tests/performance.md`). The CI builds the Windows installer, the
zip, the Linux AppImage and tar.gz, and the macOS DMGs on every push and
replaces the pre-release "nightly".

The package scripts now bundle GCC. The local Aurora/Fedora 45 tar.gz
passed the headless and offscreen launcher tests. The updated CI jobs,
the Windows installer with GCC, Linux with a graphics driver, and the
laptop with the current build still need testing.

Graphics settings (`docs/graphics.md`), both always on and off the
Patches page since the owner's decision of 2026-12-07: `no_render_mix`
keeps a fresh data folder out of the slow mix of hardware landscape and
software objects (5 against about 370 fps on the laptop).
`gpu_selection_outline` keeps the map on the card while the player
drags a selection box. Set it to 0 to compare with the original path.
`docs/tests/performance.md` records the headless Vulkan comparison.
`modern_display` rebuilds the in-game graphics panel: the monitor's sizes, fullscreen, borderless or window, one
renderer switch. Apply changes the size at once in a running game, the
game's own way; that needed the 16-bit pixel format in the runtime's
`EnumDisplayModes`. Above 1024 lines the side panel's last box, the
small view's, grows to the screen's bottom with the view; the panel's
words are translated into all the game's languages. All tested headless on
Windows. The launcher updates itself from the GitHub releases as
ReSettlered II's does (tested on Windows against a stand-in; the owner
tests the real thing). Open there: the display modes, the size change and the strip on
a real screen, the low/high labels' width in Polish and Hungarian.

The launcher's first start takes GOG's offline installer as well as an
installed folder: `runtime/inno.c` reads its Inno Setup 5.6.2 headers
and GOG's script calls, inflates the game's 513 files into `game/` in
the data folder and checks each against the installer's MD5s
(docs/game-notes.md, GOG offline installer). It also offers a copy
Heroic or Lutris installed (`runtime/elsewhere.c`). Tested on macOS
with the real installer, through to the translation and the main page;
Windows, Linux, the file dialog and the real Heroic and Lutris are the
owner's to try.

macOS builds on Apple Silicon (`host_posix.c` needed `_XOPEN_SOURCE`
for its coroutines): the TinyCC build reaches the game's main menu
headless, also from the packaged app. The CI's new `macos` job builds a
DMG for arm64 and one for Intel (x86_64, untried on a real Mac); the package brings Homebrew's clang and ld64.lld for the hot module
(`tools/clang-bundle.sh`); a real window with Metal is untried.

Linux arm64 (2026-12-08): the CI's `linux` job is a matrix like
`macos`, the second runner `ubuntu-22.04-arm`, and makes
`ReSettlered4-…-linux-aarch64.AppImage` and `.tar.gz` (named as `uname
-m` says, owner, 2026-12-08); the updater picks
the file of its own architecture. Tested on the x86-64 laptop in an
arm64 Ubuntu 22.04 container under qemu (docs/development.md): `make
tcc` and `tools/package.sh` with GCC 11 and SDL3 from source, the
AppImage starts, and the tar.gz in a bare container translated the game
(50 s), built `hot.so` with its own GCC (41 s), compiled the rest with
TinyCC (40 s), played both logo videos and drew the main menu in
software, with "Linux arm64" in its line. The CI's arm64 job built and
packaged on the real runner for v1.0.1. Real ARM hardware and a
graphics driver are left.

The launcher's main page has Other projects below Tools: a window with
ReSettlered II and a link to its GitHub page, the counterpart of
ReSettlered II's button for IV (`projects[]` in `runtime/launcher.c`).

The game's main menu has a ReSettlered IV button above Exit
(`patches/s4/menu.c`) that opens ReSettlered IV's menu in the game's
window: Settings (Show frame rate, VSync, applied at once) and the
launcher's Patches page; a patch read only at the start offers a restart.
VSync is on by default (`vsync`), against tearing. The Patches page is written on the
game's parchment. The 800x600 menus are scaled into the chosen size. A
build from uncommitted changes translates once per build, no longer at
every start. Built and seen headless and offscreen; the owner tests on a
real screen.

On Exit the GOG game asks the shell to open a demo page absent from
that copy. The runtime now returns the missing-file result and the
game exits normally. If the window has already closed, GfxEngine's
attempt to restore the class cursor gets an invalid-window result.
Tested headless on Linux with Exit from the main menu and with
`WM_CLOSE` during a free game. Both runs returned exit code 0.

## Git

The last confirmed green CI run was for `e4cb52d`. The work of
2026-12-07 before the GCC packaging change, newest first:

| Commit | What |
|---|---|
| `d007b5c` | the roadmap checklist, the handoff and `tools/hotlist.py` |
| `e4cb52d` | the program builds the hot module with the gcc beside it, the launcher's bar, `tools/gcc-bundle.sh`, log levels |
| `6e79cc8` | the hot list, `gen/hot/`, the module loaded by the TinyCC program, fault reports with the host stack |
| `8ad05c6` | x87 registers as `double` on every host |
| `772ec5d` | TinyCC's helpers as macros; the MP3 decoder measured |
| `ebd3359` | the owner's compiler plan in the roadmap |
| `ab8e79d`, `66632d7` | CI; Windows package, zip and installer |

`diag.txt` in the checkout's root is the owner's old log. Keep it out
of git. Commit and push only when asked. Use a one-line commit message
with no body, trailers or attribution.

## Packaged GCC and release checks

`tools/package.sh` puts `gcc/` beside the program on Windows and Linux.
Windows CI uses MSYS2 UCRT64. Linux CI uses GCC 11 and binutils on
Ubuntu 22.04. Each package build compiles and links a small module with
the bundled tools. `licenses/gcc/sources.txt` records the exact package
sources. Notices come from installed packages or the MSYS2 source
archives.

Local test on Aurora/Fedora 45: the complete tar.gz was 25 MiB. In a
scratch user folder with no system compiler on PATH, the first start
built `hot.so`; the next reused it and reached a free game in software
rendering. The offscreen launcher also built the module and started
the game. The cache test used a fixed test revision because a dirty
revision forces translation on every start.

Next, run the updated CI jobs and test their packages. Use a scratch user
folder for Windows first start and restart. Check that the launcher
builds and reuses `gen/hot/hot.dll`, watch Windows Defender when the DLL
is created, and check that uninstall removes the program. Run the
Ubuntu archive with a real graphics driver.

How the module is built (`module_build_hot`):

- gcc runs with `-nostdinc` (TinyCC's headers in `tcc/include`) and
  `-nostdlib`, at `-O1` like `make`'s `gen/`, on three quarters of the
  cores.
- On Windows it imports the runtime from the program by the program's
  file name and the C functions from `ucrtbase.dll`, through import
  libraries `dlltool` makes from `.def` files that come from the
  program's export table (`exports[]` in `module_tcc.c`: `G` and `V`
  entries). The entry point is a `DllMainCRTStartup` in `link.c`.
- On Linux the program exports its symbols with `-rdynamic` and the
  shared object takes them when loaded.
- `gen/hot/built.txt` (or `failed.txt`) holds `gen/source.txt`'s text, so
  nothing is built twice. Every translation deletes both files.
- On Windows gcc starts through `host_run_hidden` (`runtime/host_win32.c`,
  `CREATE_NO_WINDOW`), so no console window opens per file; confirmed by
  the owner on Windows (2026-12-07), with `hot.dll` built.

## Setting up a machine

1. Clone the repository.
2. Windows: MSYS2, and in the UCRT64 shell
   `pacman -S --needed make git zip mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-python`.
   Linux: gcc, make, pkg-config, SDL3 3.4.20 or newer (or the headers in
   `third_party/SDL3` and an installed `libSDL3.so.0`), Python 3,
   patchelf for the packages.
3. For the analysis scripts and screenshots:
   `pip install pefile capstone pillow`.
4. Link the installed game as `orig` in the checkout. On Windows:
   `New-Item -ItemType Junction -Path orig -Target "C:\GOG Games\Settlers 4 Gold"`;
   remove it only with `cmd /c rmdir orig`. On Linux:
   `ln -s /path/to/settlers4 orig`.
5. Copy `.claude/memory/*` into Claude Code's memory folder for the
   checkout (`~/.claude/projects/<path>/memory/`). Copy back what changed
   before committing.
6. `make` builds the gcc program (`build/resettlered4`, the game linked
   in). `make tcc` builds the program for players. From another Windows
   shell:
   `MSYSTEM=UCRT64 /c/msys64/usr/bin/bash.exe -lc "cd /c/path/to/checkout && make"`.
   On 16 cores: the recompiler takes about 6 s, `gen/` about 1.5 min,
   the link about 75 s.
7. For the hot module in a development build, run
   `tools/gcc-bundle.sh build/gcc` once. Then `build/resettlered4-tcc`
   finds gcc beside it. By hand, for runs with `--gen gen`, use
   `tools/hot-module.sh gen build/tcc resettlered4-tcc.exe` (in the
   UCRT64 shell on Windows); it builds with the program's own flags.

## Running, testing, measuring

```
build/resettlered4 -g orig --user-dir SCRATCH/user                          # window, play
build/resettlered4 -g orig --headless --user-dir SCRATCH/user \
    --exit-after 25000 --screenshot SCRATCH/shot.bmp > SCRATCH/run.log 2>&1
build/resettlered4-tcc -g orig --gen gen --headless --user-dir SCRATCH/u ...   # TinyCC, gen/ as made by make
build/resettlered4-tcc --user-dir SCRATCH/u                                 # the launcher window
```

- Every option is in `docs/development.md`, Running, with the click
  chains into a free game, saving, loading and a campaign. The TinyCC
  timing for a free game (map from about 75 s) is in
  `docs/tests/performance.md`.
- `SCRATCH` is a scratch folder outside the checkout. Never use the
  owner's data (`%APPDATA%\ReSettlered4`, read only) or the game folder.
  Screenshots show the game's artwork: look at them, never commit them.
- Logs work as in ReSettlered II. Normal means errors and info. `-v`
  adds the game's `OutputDebugStringA` and the runtime's repeating lines.
  `-v -v` adds every native call with its caller, hundreds of MB a
  minute in the main loop.
- Measuring:
  - `--fps` prints frame rates.
  - `--profile MS:FILE` samples the running game function from `MS` on
    and lists every function with its count.
  - The hot list: profile the TinyCC build without the module (rename
    `gen/hot/hot.dll`), then run `python tools/hotlist.py 0.99 REPORTS...`.
  - The profiler counts the time of a function reached by a jump for the
    function that jumped; the recompiler takes such targets in.
- The launcher offscreen: `SDL_VIDEO_DRIVER=offscreen` with
  `--script FILE`, lines `SECONDS click X Y`, `key NAME`, `choose PATH`,
  `shot FILE.bmp`, `quit`. `choose` answers the next folder dialog, so it
  comes before the click that opens one.
- Window tests while the owner plays on the first monitor:
  `--display 2` with `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0`, only
  `--click` and `--drag`, never SendInput.
- If `build/resettlered4(-tcc).exe` is locked, the owner is playing:
  never kill it. Link a check binary instead:
  `make TCC_BIN=build/resettlered4-check.exe build/resettlered4-check.exe`.
- BMP to PNG:
  `python -c "from PIL import Image; Image.open('shot.bmp').save('shot.png')"`.

Linux test bed on the Windows desktop: Ubuntu 26.04 in WSL 2.

- WSL's `/tmp` is a tmpfs that empties when WSL stops, so work in
  `/var/tmp`.
- SDL3 3.4.22 built from source there with `-DSDL_UNIX_CONSOLE_BUILD=ON`
  (no X11 or Wayland), so it is headless only.
- `wsl.exe` expands `$NAME` in the command before `bash -c` sees it:
  put commands into a script file.
- From Git Bash, `MSYS_NO_PATHCONV=1` keeps `/mnt/c/...` paths as they
  are.
- WSL's software Vulkan driver (lavapipe) crashes on the GPU path at
  about 55 fps. `--set software_render=1` avoids it.

## How to work a stop

The runtime stops loudly at the first thing it cannot do
(`docs/development.md`, When it stops, says what to do for each message).

1. Read the stop:
   - the guest call stack;
   - for a crash of the program itself, the host code and the host call
     stack, with module and offset, and symbols on Linux.
2. Find the caller in the generated code. Every instruction is a comment
   above its C statement: `grep -l "/\* 18c10369:" gen/*.c gen/hot/*.c`.
   The function containing an address is the nearest entry below it in
   `gen/functable.c`.
3. Find out what the game expects. Write it into `docs/game-notes.md`
   with addresses, then implement exactly that in `runtime/win32/`.
   Unknown flags or modes stop with `fatal()` instead of being guessed.
4. Class names: a vtable's slot -1 points to the complete object locator,
   +12 of that to the type descriptor, +8 of that to the name
   (`.?AVCStateSlideshow@@`).

## Pitfalls learned

- A native function that calls guest code uses `guest_call()`. If it
  returns false, an exception unwound past it and it must return at once,
  without `RET_STD`.
- `RET_STD` does not return: write `return;` after it on early exits.
  `ARG(0)` is the first argument, at `ESP+4`.
- COM objects live in guest memory as `[vtable][host index]`
  (`COM_INDEX(obj)`). Vtables come from `com_vtable(dll, iface, names)` in
  public header order.
- TinyCC never inlines. The helpers that run for nearly every guest
  instruction (`RD`, `WD`, `PUSH32`, `FPUSH` and the like) are macros
  under `__TINYC__` in `runtime/cpu.h` and `fpu.h`. New ones should be
  too.
- TinyCC folds `MEM` plus a constant into one 64-bit address and then
  addresses it with a 32-bit displacement. For TinyCC, `MEM` is
  therefore a `static const` pointer it does not fold.
- The runtime and TinyCC's code share `cpu`: `fpreg` must stay the same
  type in both (`double` everywhere now).
- The Bash tool eats backslashes in heredocs and inline code. Write text
  with backslashes through the Write and Edit tools, and check new files
  for NUL bytes.
- The recompiler reruns when `recomp/`, Capstone or `config/*.json`
  change; `make` then rebuilds only the generated files whose text
  changed.
- Code pages: GDI text follows the font's charset (1252, 1250, 1251).
  Elsewhere 0x80 to 0x9f are still treated as Latin-1.

## What exists

| File | What |
|---|---|
| `recomp/` | analysis (`an.c`), C generation (`codegen.c`), `gen/` with the hot split and jump closure (`recomp.c`) |
| `runtime/main.c` | options, log levels, fatal stops with guest and host stacks, start |
| `runtime/module_static.c`, `module_tcc.c` | the tables of `gen/` linked in (make), or translated and compiled at start with TinyCC and the hot module (make tcc) |
| `runtime/loader.c`, `vfs.c` | modules and their DLL entry points; `C:\Settlers4` mapped to the game folder (read) and the user folder (write) |
| `runtime/video.c`, `gpu.c` | the SDL window and frames; the Direct3D 7 path on SDL_GPU |
| `runtime/audio.c`, `thread.c` | SDL audio; cooperative guest threads on host coroutines |
| `runtime/host_win32.c`, `host_posix.c` | memory, coroutines, faults with the host pc, host backtrace |
| `runtime/profile.c` | `--profile` |
| `runtime/win32/` | KERNEL32, USER32 (`window.c`, `user32.c`), GDI32, DirectDraw, Direct3D, DirectSound, the registry, SEH, COM |
| `runtime/launcher.c`, `ui.c`, `drawn.c`, `s4pics.c` | the launcher window, its drawing, the game's menu pictures |
| `runtime/inno.c`, `elsewhere.c` | GOG's offline installer unpacked; a copy Heroic or Lutris installed |
| `runtime/mod.c`, `patches/s4/` | patches (`drag_scroll`, `drag_board`, `skip_intro`, `software_render`, `game_language`; always on: `no_render_mix`, `modern_display` and `menu`, the line and the ReSettlered IV button on the main menu), addresses in `patches/s4/gog/addr.h` |
| `runtime/update.c` | the launcher's updates from GitHub, as in ReSettlered II |
| `tools/` | `package.sh`, `gcc-bundle.sh`, `hot-module.sh`, `hotlist.py`, `pescan.py`, `logo.py`, `shaders.py` |
| `packaging/`, `.github/workflows/build.yml` | installer, `.desktop` file, README and licences for players; CI |

## Key facts about the game (details in docs/game-notes.md)

- Main loop: `WinMain` calls `f_004eab90` per frame (0x582dfa); the
  screen queue is at 0x7b93cc.
- Render flags for `InitEngine` at 0x7b939c: bit 0 LandscapeHardware,
  bit 1 ObjectHardware, bit 4 PureSoftwareMode, bit 5 ForceBlit.
- Language: `Language` in `Config/MiscData1.cfg` decides it (GOG ships 0,
  English), reloaded by `f_004ec0d0`.
- FPU: the game sets 24-bit precision and rounding toward zero itself
  (`_controlfp(0xa031f, 0x30f031f)`, game-notes, FPU mode).
- `MusicEnabled = 0` only mutes the music stream; `mp3dec.asi` keeps
  decoding.
- Miles: plugins loaded at 0x2112599a, mixer thread 0x211015b0, stream
  thread 0x2111c5d0.
- Where the time goes, by path: game-notes, Hot code.
- The game believes it is installed in `C:\Settlers4` and runs in
  `C:\Settlers4\Exe`.

## Decisions on record

- **Translation:** the recompiler is C with Capstone, the build is Make.
  `MSVCRT`, `MSVCP60`, `MSVCIRT`, Miles and Bink are translated, not
  replaced. No emulation.
- **Patches:** fixes and features are switchable patches. Every game
  function has a weak alias.
- **Platforms:** Windows and Linux first, then macOS, Android
  experimental, multiplayer last and optional.
- **Rendering:** the game's Direct3D 7 path on SDL_GPU by default, its
  software renderer as the fallback (2026-12-06).
- **Sound:** cooperative guest threads, DirectSound mixed in software on
  SDL audio.
- **Text:** bundled Liberation Sans for Arial, rendered with
  stb_truetype.
- **Game language** (owner, 2026-12-07): the copy's own unless the
  player chooses another in the launcher.
- **Compiler** (owner, 2026-12-07):
  - Nothing compiles while the game is played.
  - The launcher's visible translation step builds the measured hot
    functions with gcc on three quarters of the cores; TinyCC compiles
    the rest.
  - gcc ships in the package.
  - The hot list is measured, never guessed, kept per game version in
    the configs.
- **x87 registers** (owner, 2026-12-07): `double` on every host.
- **Licence:** GPL 3 or later (owner, 2026-12-07).
- **Logs:** levels as in ReSettlered II (2026-12-07).
- **Graphics settings** (owner, 2026-12-07): the rebuilt graphics panel,
  sizes and display modes (`modern_display`) and `no_render_mix` are
  always on and no patches; switched off the game broke on a modern
  screen (`docs/graphics.md`). First they were patches on the Patches
  page.
- **Size change** (owner, 2026-12-07): a new size takes effect at once
  in a running game; the next map only if that had failed.
- **Updates** (owner, 2026-12-07): as in ReSettlered II
  (`runtime/update.c`, docs/launcher.md step 6); a package follows the
  channel it came from (`version.txt`), one Update button (owner,
  2026-12-08; it opens the release's page where the package cannot
  replace itself).
- **Strip below the side panel** (owner, 2026-12-07): the last box, the
  small view's, grows to the screen's bottom and the view with it; the
  tiled texture tried first looked bad.
- **Panel texts** (owner, 2026-12-07): Claude translates the new words
  into every language of the game.
- **Launcher navigation** (owner, 2026-12-07): Settings, Patches and
  Tools go back with the game's gems at the bottom right, as the game's
  own pages do, not with a Back button; the Patches page turns its pages
  with them.

## Open questions for the owner

- Readable names in the generated code: demangled DLL exports, RTTI
  class names for vtable functions, a names list per config, as
  comments or aliases next to `f_XXXXXXXX`. Not decided.
- Everything else that is open is in `docs/open.md`.
