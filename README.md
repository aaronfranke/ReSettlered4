# ReSettlered IV

Static recompilation of *Die Siedler IV Gold* (*The Settlers IV Gold*,
Windows, the GOG version) to native code. A recompiler (`recomp/`)
translates the game's x86 code, `S4_Main.exe` and every DLL it ships,
into C, and a runtime provides Win32, DirectX and the PC hardware with
SDL3 and ordinary host calls. No Wine, no CPU emulator: the game code runs
as compiled C.

The repository holds no game files. You need your own copy.

ReSettlered IV is the sister project of
[ReSettlered II](https://github.com/fthomys/ReSettlered2), which does the
same for Die Siedler II Gold, and follows its methods and its patches.

## Download

[Releases](https://github.com/fthomys/ReSettlered4/releases) have a
package for each system; the newest build of `main` is the pre-release
[nightly](https://github.com/fthomys/ReSettlered4/releases/tag/nightly),
made anew for every push:

| System | Package |
|---|---|
| Windows 10 and 11, 64 bit | `ReSettlered4-…-windows-x86_64-setup.exe`, an installer that needs no administrator rights, or the same as `ReSettlered4-…-windows-x86_64.zip` to unpack anywhere |
| Linux x86-64 and arm64 | `ReSettlered4-…-linux-x86_64.AppImage` (`-linux-aarch64.AppImage` on ARM): make it executable and start it; or `ReSettlered4-…-linux-x86_64.tar.gz` (`-linux-aarch64.tar.gz`): unpack it anywhere and start `resettlered4` |
| macOS 11 or newer | `ReSettlered4-…-macos-arm64.dmg` (Apple Silicon) or `ReSettlered4-…-macos-x86_64.dmg` (Intel): drag ReSettlered4.app into Applications; it is not signed, so open it once, then allow it under System Settings, Privacy & Security ("Open Anyway") |
| Android | later, as in ReSettlered II |

They hold the launcher program and GCC, no game code. Its first start
asks for the folder your Siedler IV is installed in, or for GOG's offline
installer (`setup_the_settlers_4_gold_….exe`), which it unpacks into its
data folder itself, so Linux and macOS need no Windows to install the
game; a copy Heroic or Lutris installed is offered first. It then
translates the game on your machine and lets the bundled GCC compile the
parts that run most (see [The launcher build](#the-launcher-build)). An
installed game stays where it is and is only read. The packages are not
signed: Windows SmartScreen wants "More info", then "Run anyway".
Once installed, the launcher looks for a newer version at every start, on
the channel the package came from (releases or nightly), and offers it on
its main page; under Settings it can follow the other channel instead, or
not look at all. The installer, the Linux AppImage, the Linux tar.gz and
the macOS app update themselves; for the zip, Update opens the release's
page with the download.

## Status

| Part | State |
|---|---|
| Startup, menus, free games, Exit from the main menu | works |
| Saving and loading | works |
| Campaigns, Add On, Mission CD | the first missions start; none played to its end yet |
| Keyboard, mouse | works; the game's shortcuts not tested yet |
| Graphics card (the game's Direct3D 7 path on SDL_GPU: Direct3D 12, Vulkan, Metal) | works on Windows with Direct3D 12 and Vulkan; Metal not tried yet in a real window |
| The game's software renderer | works; taken when no card is usable or `software_render` is on |
| Sound effects, music, Bink videos | works; the campaign videos not tried yet |
| Resolutions of the monitor, fullscreen, borderless, window | built: the rebuilt graphics panel changes the size in a running game; the display modes not yet seen on a real screen |
| The side panel above 1024 lines | its last box, with the small view, grows to the screen's bottom |
| Game language (all languages of the copy the runtime can show) | works; chosen in the launcher |
| ReSettlered IV's line (system, revision) on the game's main menu, above its copyright | works |
| ReSettlered IV's menu from the game's main menu (a button above Exit): Settings (frame rate, VSync) and Patches | built, the owner tests |
| Patches page in the launcher | works |
| Launcher window (`make tcc`): game folder, translation, GCC step, Play, Settings, Patches, Tools, Other projects | works on Windows; offscreen on Linux |
| GOG's offline installer as the source, unpacked by the launcher; a copy Heroic or Lutris installed offered | built; unpacked, translated and shown on macOS with the real installer, not yet on Windows and Linux |
| Launcher updates from GitHub (releases or nightly) | built; tried on Windows against a stand-in, not yet with a real release or on Linux |
| Packages: Windows installer and zip, macOS DMG, Linux AppImage and tar.gz (x86_64 and arm64), built by GitHub Actions | built for every push to `main` and every tag `v*`; the installer with GCC and the AppImage are not tried yet; the arm64 Linux package built by the CI, run so far only under qemu |
| Multiplayer (LAN) | not yet |
| Map editor | not supported |
| Windows 11 (x86-64, built with MSYS2) | tested; the owner plays it |
| Linux | both programs build and run (Fedora Aurora 45); a real graphics driver with the package not tried yet |
| macOS (Apple Silicon; Intel built by the CI, untried) | both programs build; the TinyCC build reaches the game's main menu headless, the DMGs are built by the CI and bring clang for the optimizing step (Homebrew's llvm and lld) in place of GCC; a real window, Metal and play not tried yet |

Supported executable, version 2.50.1516 of the Gold edition:

| Version | `S4_Main.exe` sha256 | Config |
|---|---|---|
| GOG | `4b1670e105a2e75da73f6248d8ac88264543c5480b3fa19066a3d61d95ce29b1` | `config/s4_main-gog-2.50.1516.json` |

Every DLL the game ships has a config of its own in `config/`, matched by
sha256; a copy with another version or a changed file is refused with a
message. A free game at 1280x1024 runs at 117 to 146 frames a second on
the graphics card (`docs/tests/performance.md`). Everything open is in
[docs/open.md](docs/open.md).

## Build

Requirements: GNU make, gcc and SDL3 (headers are bundled in
`third_party/SDL3` for systems without its development package). Python
is needed only for the developer tools and the shaders.

```
make GAME=/path/to/settlers4
build/resettlered4 -g /path/to/settlers4
```

`GAME` is the installed game folder with `Exe/`, `Gfx/` and so on;
without it `make` takes `orig`, a link to the game in the checkout that
git ignores. The first `make` builds the recompiler (`recomp/`, in C with
Capstone), translates the game into `gen/` and compiles everything into
`build/resettlered4`, the game linked in. On 16 cores the recompiler takes
about 6 seconds, `gen/` about 1.5 minutes and the link about 75 seconds;
`make` uses all cores by default. Details, the shaders and the packages:
[docs/development.md](docs/development.md).

### Windows

Build in the UCRT64 shell of [MSYS2](https://www.msys2.org/), which
brings GNU make, gcc and SDL3:

```
pacman -S --needed make git zip mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-pkgconf \
    mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-python
make
build/resettlered4.exe -g orig
```

`make` takes no game path with spaces, so link the game into the
checkout as `orig` first, in PowerShell:
`New-Item -ItemType Junction -Path orig -Target "C:\GOG Games\Settlers 4 Gold"`.
Remove it only with `cmd /c rmdir orig`, which deletes the link and
leaves the game alone. The build copies `SDL3.dll` next to `resettlered4.exe`, so
`build/` runs on its own, outside MSYS2 too.

### Linux

gcc or clang, make, pkg-config and SDL3 3.4.20 or newer; without SDL3's
development package the build takes the headers in `third_party/SDL3` and
links the installed `libSDL3.so.0`.

```
ln -s /path/to/settlers4 orig
make
build/resettlered4 -g orig
```

### macOS

With the Xcode command line tools (`xcode-select --install`) and
[Homebrew](https://brew.sh/) (`brew install sdl3 pkgconf llvm lld`), `make tcc`
builds `build/resettlered4-tcc` on Apple Silicon; `tools/package.sh`
makes the DMG, with Homebrew's clang and ld64.lld for the hot module
(`tools/clang-bundle.sh`) where the other systems bring GCC.

## Running

```
build/resettlered4 -g /path/to/settlers4
```

| Option | Effect |
|---|---|
| `-g DIR` | the game's install folder (holding `Exe/`, `Gfx/`, ...) |
| `--user-dir DIR` | data folder for saved games and settings instead of the platform's |
| `--set KEY=N` | a setting or patch for this start, over `settings.ini` (`runtime/patchlist.h`), for example `--set skip_intro=1` |
| `--fps` | log the frames shown per second every five seconds |
| `--display N` | open the window on display `N` |
| `--log FILE` | also write the log to a file |
| `-v` | more log output: the game's own debug output; twice, every native call too |
| `--headless` | no window, for automated tests |
| `--gen DIR` | `make tcc` program: compile the translated sources in `DIR` instead of translating the game |

The options for tests (`--click`, `--drag`, `--type`, `--screenshot`,
`--exit-after`, `--profile`, ...) are in
[docs/development.md](docs/development.md#running).

### The launcher build

`make tcc` builds `build/resettlered4-tcc`, the program the packages are
made from ([docs/launcher.md](docs/launcher.md)). It holds no code of the
game: it translates the player's copy into `gen/` in the data folder,
lets the GCC beside it compile the measured hot functions into
`gen/hot/hot.dll` (or `hot.so`) on three quarters of the cores, and
compiles the rest with TinyCC at every start. Nothing is compiled while
the game is played.

```
build/resettlered4-tcc
```

Started without `-g`, it opens the launcher window, in German or English.
The first start asks for the folder Die Siedler IV is installed in, or
GOG's offline installer, which it unpacks into the data folder, and
translates the game, with a bar for each step. Afterwards the window is
the game's own main menu, built from the pictures of your copy: Play,
Settings (language, game language, graphics card or software, how much
the log records, showing the frame rate, the update channel), Patches (below) and Tools (another
game folder, unpacking a GOG installer, translating again, opening the saved games, the data folder
and the log, looking for updates). Other projects opens a window with ReSettlered II and a link to
its GitHub page.
Back is the gem at the bottom right, as on the game's own pages. The
window hides while the game runs and comes back when it ends; an error
opens a window with the game's message.

### Saved games and settings

ReSettlered IV only reads the game folder. The game believes it is
installed in `C:\Settlers4`; what it writes there goes to the player's
data folder instead: `%APPDATA%\ReSettlered4\` on Windows,
`~/.local/share/ReSettlered4/` on Linux (`--user-dir` picks another one).

| Path | What |
|---|---|
| `settings.ini` | the patches and the launcher's settings: game folder, languages, display size and mode, log level |
| `Save/` | the game's saved games (`<name>.exe`, as the game names them) |
| `Config/` | the settings the game writes (`GameSettings.cfg`), and `MiscData1.cfg` when a game language is chosen |
| `resettlered4.log` | what happened at the last start, for bug reports; the start before is in `resettlered4-previous.log` |
| `gen/`, `gen/hot/` | the launcher's translation of the game and the module GCC built from it |

### Sound, music and videos

Miles (`mss32.dll` and its `.asi` plugins) and Bink (`binkw32.dll`) are
translated with the game, not replaced. Their threads run as cooperative
guest threads, one at a time. DirectSound is a software device mixed onto
SDL audio, so sound effects, the music and the videos' sound come out of
whatever SDL plays on.

### Graphics card and software renderer

The game draws its landscape and objects through Direct3D 7. The runtime
puts that path on the graphics card with SDL_GPU (Direct3D 12, Vulkan or
Metal, with shaders compiled ahead of time in `runtime/gpu_shaders.h`).
Without a usable card, or with `software_render` on (launcher, Settings),
the game's own software renderer draws instead. The game's own default
for a fresh install, landscape on the card and objects in software, reads
every frame back from the card and is slow, so the runtime always keeps
the objects on the card whenever the landscape is (`no_render_mix`).
The selection outline also stays on the card. Set
`gpu_selection_outline=0` in `settings.ini` to use the original pixel
path for comparison.

### Modern resolutions

The game's graphics panel offers 800x600, 1024x768 and 1280x1024. The
runtime always rebuilds the panel behind the computer icon in the side
panel (`modern_display`): every size the monitor reports plus the game's
800x600, 1024x768 and 1280x1024, three at a time with arrows to page
through them; fullscreen, borderless or a window; one switch for graphics
card or software, with texture quality and filtering as before. Apply
changes the size at once, through the game's own resolution change, also
in a running game. The game's GUI is laid out for at most 1024 lines;
above that the side panel's last box, the one with the small view of the
map, grows to the screen's bottom and its view shows as much more. This
is no patch and has no switch: the game needs it on a modern screen. The
game draws its menus at 800x600; with a size chosen they are scaled into
it, so the screen and the window keep that size from the menu to the map.
How it works: [docs/graphics.md](docs/graphics.md).

### Game language

The copy's `Config/MiscData1.cfg` decides the game's language (the GOG copy
ships English). The launcher's Settings offer every language the copy has
texts for that the runtime can show, each in its own name: English,
Deutsch, Français, Español, Italiano, Polski, Svenska, Dansk, Norsk,
Magyar, Čeština, and Suomi and Русский when a copy has them. The choice
writes the data folder's copy of `MiscData1.cfg` (`game_language`); the
rebuilt graphics panel speaks every one of these languages too.

### Patches

The launcher's Patches page lists every change to the game that a player
switches, written on the game's parchment and turned with its gems. The
game's main menu has a ReSettlered IV button above Exit, which leads to
the same page and to the settings that apply at once (Show frame rate,
VSync); there a change applies at once, and one that needs a restart
offers it.
What is not ticked plays as in the original.
The list is in `runtime/patchlist.h`; `--set KEY=0` or `1` overrides it
for one start.

| Patch (English / German) | Key | Default | What it does |
|---|---|---|---|
| Dragging with the right button / Ziehen mit der rechten Maustaste | `drag_scroll` | on | the right button drags the map also when scrolling at the screen border is on |
| Grab the map / Karte greifen | `drag_board` | on | the right button grabs the map as in ReSettlered II: the map follows the pointer, which stays free |
| Skip intro / Intro überspringen | `skip_intro` | off | no Ubisoft or Blue Byte logo and no opening cinematic: the game starts in the main menu |

`software_render` (off) is under Settings, as "graphics card or software".

### Patches in code

A patch is C code in `patches/s4/` that the build links into the game. It
can replace any recompiled function (`MOD_REPLACE`, with `MOD_ORIGINAL` to
run the game's own) or hook a place inside one (`MOD_HOOK`, listed with
its allowed targets under `"hooks"` in the module's config). The game
addresses a patch needs are in one table per version
(`patches/s4/gog/addr.h`), each found in the binary and written into
[docs/game-notes.md](docs/game-notes.md) first. A patch switched off falls
through to the original function.

## How it works

The full description is in [docs/architecture.md](docs/architecture.md);
[docs/](docs/README.md) also covers development, the game's internals and
the roadmap.

`recomp/` loads each PE module, relocates it to a fixed base and follows
its code from the entry point, the exports and every pointer it finds;
`S4_Main.exe` has no relocations, so candidates in its data are checked
before they count as code. `recomp/codegen.c` writes one C function per
guest function, with every instruction as a comment above its statement.
Registers and flags live in a global `cpu` struct; flags are only
computed where a later instruction reads them. Calls into the operating
system's DLLs (KERNEL32, USER32, GDI32, DirectDraw, Direct3D, DirectSound,
...) go to addresses the runtime answers natively; a call it does not
know stops with the DLL's and the function's name.

Guest memory is one 4 GiB reservation at a fixed host address, so a
guest pointer is an offset into it. The runtime (`runtime/`) implements
what the game calls:

| File | Provides |
|---|---|
| `main.c` | options, log levels, stops with the guest and host call stacks |
| `loader.c`, `vfs.c` | the modules and their entry points; `C:\Settlers4` mapped to the game folder (read) and the data folder (write) |
| `win32/` | KERNEL32, USER32, GDI32, the registry, structured exceptions, COM |
| `win32/ddraw.c`, `win32/d3d.c`, `gpu.c` | DirectDraw and Direct3D 7, the latter on SDL_GPU |
| `video.c` | the window, display modes and frames |
| `audio.c`, `win32/dsound.c`, `thread.c` | DirectSound on SDL audio; cooperative guest threads on host coroutines |
| `host_win32.c`, `host_posix.c` | memory, coroutines, faults with the host's code address |
| `module_static.c`, `module_tcc.c` | the translated game linked in (`make`), or translated and compiled at start (`make tcc`) |
| `launcher.c`, `ui.c`, `drawn.c`, `s4pics.c` | the launcher window, its drawing, the game's menu pictures |
| `inno.c`, `elsewhere.c` | GOG's offline installer unpacked; a copy Heroic or Lutris installed |
| `mod.c` | patches |

## Adding a game version

Only the GOG version 2.50.1516 is supported. Another build of the game
needs a config for each module that differs (matched by sha256) and its
own table of addresses for the patches, next to `patches/s4/gog/addr.h`.
The runtime stops loudly at the first address it cannot run, which is how
the configs grow ([docs/development.md](docs/development.md#when-it-stops)).

## Third-party code

| Directory | What | License |
|---|---|---|
| `third_party/SDL3` | SDL 3.4.22 public headers, used when pkg-config has no sdl3 | zlib |
| `third_party/capstone` | Capstone 5.0.9, the x86 part: the recompiler's disassembler | BSD 3-clause; the X86 tables from LLVM under `LICENSE_LLVM.TXT` |
| `third_party/tinycc` | TinyCC 0.9.28rc (libtcc), compiles the game code in the launcher build | LGPL 2.1 or later; parts MIT (`RELICENSING`) |
| `third_party/stb` | stb_truetype 1.28, renders the fonts | public domain (or MIT) |
| `third_party/lzma` | the LZMA SDK's decoder (7-Zip 26.06), the GOG installer's headers | public domain |
| `third_party/tinf` | tinf 1.2.1, inflates the GOG installer's parts | zlib |
| `third_party/liberation-fonts` | Liberation Sans, metric-compatible with Arial, for the game's text and the launcher | SIL Open Font License 1.1 |
| `third_party/cinzel` | Cinzel Black, the title of the launcher window (weight 900 of Google Fonts' variable Cinzel, commit 45071f0) | SIL Open Font License 1.1 |
| `third_party/unifrakturcook` | UnifrakturCook, the R of the logo in `tools/logo.py`; the program does not contain it | SIL Open Font License 1.1 |

The Windows and Linux packages include GCC and binutils for the hot
module, under their own licenses; the package's `licenses/gcc/sources.txt`
lists the exact sources. The logo in `assets/` (ReSettlered II's gold R
with a Roman IV, drawn by `tools/logo.py`) is the project's own and under
its license.

## License

ReSettlered IV is free software under the GNU General Public License,
version 3 or (at your option) any later version; see [LICENSE](LICENSE).
The third-party code above keeps its own license. The game is not part of
this project: its files, and a build made from them, stay under Blue
Byte's and Ubisoft's copyright, so never share `gen/`, `build/` or a
program `make` built. The packages for players are made from the launcher
program (`make tcc`), which holds no game code.

## AI disclosure

Most of this project was written by AI. Claude (Anthropic), working in
Claude Code, wrote the bulk of the recompiler, the runtime, the patches and
the documentation. The maintainer set the goals, tested the game and
decided what went in. `CLAUDE.md` and `.claude/memory/` are the notes
Claude works from in this repository.
