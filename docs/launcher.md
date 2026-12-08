# Launcher

Players who download a release get one program per system and no build
tools: no make, no MSYS2. They point it at their copy of Die Siedler IV
Gold, and it translates the game on their machine. This page holds the
plan, the decisions and the state. ReSettlered II (`../ReSettlered`,
`docs/launcher.md` there) is the model: the same scheme, the same kind of
window, a look of its own.

## What a release contains

| In the release (our code) | Made on the player's machine |
|---|---|
| Runtime (Win32, DirectX, sound, input) | `gen/`, the translated modules |
| Recompiler, in C, with Capstone | the machine code TinyCC makes from it |
| libtcc (TinyCC as a library) | |
| Launcher window, fonts | |
| Patches, configs, headers (addresses, no game bytes) | |

Nothing derived from the game is distributed, as with the repository.

## For the player

1. Install (Windows installer, DMG, AppImage or tar.gz) and start
   ReSettlered IV.
2. First start: choose the Siedler IV folder, or GOG's offline installer,
   which the launcher unpacks into the data folder (step 8) so Linux and
   macOS need no Windows; a copy Heroic or Lutris installed is offered
   first. The recompiler checks every module against the configs'
   sha256, so another version or a modified file is refused with a
   message.
3. The program translates the game into `gen/` in the data folder, lets
   the gcc it ships compile the hot functions into `gen/hot/` (owner,
   2026-12-07: gcc comes in the package), and starts it. The game stays where it is installed and is only read;
   saves and settings go to the data folder.
4. Afterwards: play, settings, patches, change the game folder, open the
   log.

## Decisions

- **The game stays in place** (owner, 2026-12-06). ReSettlered II copies
  its 40 MB game into the data folder; Siedler IV has 729 MB, and the
  runtime already only reads the game folder. The launcher remembers the
  folder; if it disappears, the player chooses it again.
- **GOG's offline installer as a source** (owner, 2026-12-08): read by
  our own C code (`runtime/inno.c`), not by a shipped innoextract, so no
  C++ comes into the build and nothing stands in Android's way; only
  the Inno Setup version GOG's installer has, anything else stops with
  its version. The game goes to `game/` in the data folder without a
  question. At the first start the launcher looks for a copy Heroic or
  Lutris installed and offers it.
- **Look: drawn by us in the game's style first, the game's own pictures
  later** (owner, 2026-12-06). The menus of Siedler IV are moss green
  stone with gold vine frames, blue gems at the corners, brown rock
  around them, and bronze buttons with a gold rim and white bold
  lettering. The launcher draws that itself, so it works at the first
  start before any game files are known. The game's menu pictures are in
  its own formats (`Gfx/*.gfx`, `*.gh5`, `*.gh6`); once their format is
  found in GfxEngine's code (docs/game-notes.md), the player's copy
  supplies the backgrounds.
- **Patches page in the launcher first, in the game later** (owner,
  2026-12-06): a page in the game needs hooks into GuiEngine2's menus,
  which have to be understood first.
- **Compiling**: TinyCC at every start (about 4 s for all of `gen/`), as
  in ReSettlered II. Its code is too slow for Siedler IV on its own
  (about 20 fps on the graphics card path where gcc gives about 120), so
  the owner's decision from milestone 5 stands: an optimising compiler
  shipped with the program builds the fast version in the background,
  once per game version, cached in the data folder (roadmap 5). Not
  built yet.
- **Packages like ReSettlered II's** (unsigned): an Inno Setup installer
  and a zip for Windows, a DMG for macOS (since 2026-12-08), an AppImage
  and a tar.gz for Linux, built by GitHub Actions.

## Steps

1. **Translation in the program** (done, 2026-12-06): `make tcc` builds
   `build/resettlered4-tcc`, which links the recompiler and Capstone in.
   Started with `-g GAME` and without `--gen`, it translates the copy
   into `gen/` in the user folder by starting itself again as
   `resettlered4-tcc --translate GAME OUT` (the recompiler never frees
   its memory, and a crash in the analysis then ends only that process;
   its output goes to the log as `translate:` lines), then compiles that
   with TinyCC. `gen/source.txt` names the program's revision and
   S4_Main.exe's sha256; while both match, the next start skips the
   translation. With `gcc/` beside the program (`tools/gcc-bundle.sh`:
   the driver, cc1, collect2, as, ld and on Windows dlltool, 55 MB) it
   then builds the hot module (`module_build_hot`, three quarters of the
   cores, about 6 to 9 s on the desktop; docs/architecture.md, Start):
   without a C library (TinyCC's headers, `-nostdlib`), importing the
   runtime from the program and the C functions from `ucrtbase.dll` on
   Windows through `dlltool`'s import libraries, from the process on
   Linux. A failed build writes `gen/hot/failed.txt` and is not tried
   again until the next translation; the game then runs on TinyCC's
   code alone and the launcher says so once. On Windows gcc starts
   through `host_run_hidden` (`CreateProcessW` with `CREATE_NO_WINDOW`),
   not SDL: the launcher has no console, so each gcc started through SDL
   opened a console window of its own (owner, 2026-12-07: looks like
   malware). SDL's background flag would hide them too, but its processes
   then always report exit code 0. The owner translated again on Windows
   (2026-12-07): no console window, and the module was built. A build from uncommitted changes (`+` in its revision)
   translates once after each build: the program file's time is part of
   the stamp in `gen/source.txt` (until 2026-12-07 such a build
   translated at every start, gcc included). The configs come along in `tcc/config/`.
   Measured: translating 6.2 s, compiling 3.6 s, so about 10 s from
   start to the game's first window. The log goes to `resettlered4.log`
   in the user folder (the run before in `resettlered4-previous.log`),
   and a stop opens a message box with the message and the log's path,
   except headless. On Windows, `libiconv-2.dll` must lie next to
   `SDL3.dll`: found through PATH instead (Git's, say), it garbled the
   command line SDL built for the translating process.
2. **Launcher window** (done, 2026-12-06): `resettlered4-tcc` started
   without `-g` (and not headless) opens it (`runtime/launcher.c`, the
   kit in `runtime/ui.c`), 800x600 design pixels scaled to the display,
   in German or English as the system is set or as chosen in its
   language window. The look, all drawn from noise and shapes, nothing
   taken from the game: brown rock behind, panels of moss green stone in
   a gold band with a blue gem at each corner, page titles on a bronze
   plate, bronze buttons with a thin gold rim and white bold lettering
   (Liberation Sans Bold, as the game's Arial), the title "ReSettlered
   IV" in Cinzel's Roman capitals with the gold of the logo.
   - First start: a parchment scroll under the logo and title asks for
     the game folder (the system's folder dialog). Before the copy is
     known, the scroll and the wooden bars are drawn in code in the
     shapes and sizes of the game's pictures (`runtime/drawn.c`: cream
     paper with brown stains and torn, curled yellow edges, a rolled top
     between dark knobs with silver domes, a dark rod with a bronze braid
     and silver rings, brown planks with a light rim), on a calmer rock,
     so the first start looks like the windows afterwards (owner,
     2026-12-07). A window above the first start (languages, an error)
     takes the place of its scroll. The scroll's buttons: Quit, Game
     folder… and GOG installer… (step 8); when Heroic or Lutris has the
     game, its folder takes the place of the paragraph on choosing one,
     with Use this copy above the buttons (Return takes it). A folder
     without `Exe/S4_Main.exe` is refused with a message; otherwise the
     folder goes into `settings.ini` (`game_dir`) and the game is
     translated, with a bar while it runs. A copy the configs do not know fails in
     the recompiler, whose last message the error window shows.
   - Main page, laid out like the game's main menu: one panel, the title
     at the top right, a column of buttons below it (Play, Settings,
     Patches, Tools, Other projects, and Quit at the foot), the logo large on the left
     where the game has its figures, the game folder and the version line
     at the foot.
   - Other projects (owner, 2026-12-08, as ReSettlered II's "Discover other
     ReSettlered projects"): a window with the other recompilations, each
     with a line on what it is and "Open on GitHub"; for now that is
     ReSettlered II. The list is `projects[]` in `launcher.c`, the texts
     are in `launcher_de.c` and `launcher_en.c`.
   - Settings: language, game language, drawing (graphics card or
     software, the `software_render` patch), log as in ReSettlered II
     (normal; detailed, `-v` for the game: its own debug output and the
     runtime's repeating lines; everything, `-v -v`: every native call
     too), Show frame rate (owner, 2026-12-08, as in ReSettlered II:
     `show_fps`; `video.c` writes two lines into the game window's top
     left corner in SDL's 8x8 font, once a second: frames per second,
     the average and the longest gap between frames, the game's size,
     graphics card or software, the display's refresh rate and what
     presenting took; `--fps` keeps logging every five seconds). The translation page shows the gcc step with its own title
     ("Optimizing the game") and line ("GCC is optimizing the translated
     game: 12 of 37.", owner, 2026-12-07) and a bar counting the files. Every step on that page (unpacking, translating, optimizing)
     shows how long it has taken and, from the share done, about how long it
     still takes (owner, 2026-12-08); the translating bar counts the modules, from
     the translator's "translating N modules" and one line per module, which it
     flushes and `module_translate` reads as they come. The game language (owner, 2026-12-07: its own
     setting, apart from the launcher's language) opens a scroll with
     "As installed" (the copy's own `Config/MiscData1.cfg`) and, in three
     columns, every language the copy has texts for (`Txt/S4_Texts.dat<n>`
     loose or in `game.lib`) that the runtime can show, each in its own
     name: English, Deutsch, Français, Español, Italiano, Polski,
     Svenska, Dansk, Norsk, Magyar, Čeština, Suomi, Русский (the GOG copy
     has the first eleven). The choice goes to `game_language`, which the
     patch hands to the game; the main page's logo follows it (picture
     130 for German, 131 otherwise). A click fires only one button, so a
     window it opens does not take the same click. Patches: the comfort group of `runtime/patchlist.h` with a
     tick and a line on each (`drag_scroll`, `drag_board`, `skip_intro`;
     `no_render_mix` and `modern_display` were on it until the owner made
     them always on, 2026-12-07). With the game's pictures they are written in
     ink on the game's parchment (roll 214, sheet 216, rod 215), as many as
     the sheet holds above the gems (owner, 2026-12-07: on the moss the small
     lines were hard to read); without them, four to a page. The page is turned with the gems of the
     bar at the bottom right, as on the game's own pages (owner,
     2026-12-07): pictures 65 and 67 of `Gfx/0.gfx` (66 and 68 pressed),
     43 by 65, at 512,516 and 679,516 as measured on the game's map
     settings; the left gem goes back a page or to the main page, the
     right one shows only where another page follows, the oval between
     them holds the page count. Settings and Tools go back with the left
     gem too (owner, 2026-12-07: back as in the game). Without the game's
     pictures, Back and Next buttons.
     Skip intro is off by default and skips all three startup videos
     (the Ubisoft and Blue Byte logos and `S4.bik`). Tools:
     another game folder, unpacking a GOG installer (step 8), translating
     again, opening the saved games, the data folder and the log.
   - Play translates first when `gen/source.txt` is out of date, then
     starts this program again with the window's own options and `-g
     GAME --gen DATA/gen --launched`. The window hides meanwhile and reads
     what the game prints; a `[fatal]` line or an exit code other than 0
     opens the error window when the game ends. The game appends to the
     window's `resettlered4.log` (both open it in append mode) and shows
     no message box of its own.
   - Test scripts: `--script FILE` with `click X Y`, `key NAME`, `choose
     PATH` (the answer to the next folder or file dialog), `shot FILE` (BMP) and
     `quit`, timed in seconds; with `SDL_VIDEO_DRIVER=offscreen` no window
     appears, and the game the window starts inherits that. Tested so on
     Windows: first start, translation, every page, Play and the window
     coming back after the game. Not tested yet: the system's folder
     dialog and opening folders, which need a desktop, and Linux.
   - The logo and the icons come from `tools/logo.py` (`assets/`, see its
     README): ReSettlered II's R with IV in place of II (owner,
     2026-12-06). The windows of the launcher and the game have it as
     their icon, the Windows program as its icon in Explorer.
   - With the game folder known, the pages are the game's own menus
     (owner, 2026-12-06: as ReSettlered II rebuilds its game's menus
     from the copy): the window reads `Gfx/0.gfx` and its index and
     palette files from `gfx.lib` of the player's copy each time it opens
     (`runtime/s4pics.c`, formats in docs/game-notes.md, Menu pictures)
     and puts the pictures together as the game does. The main page is
     the game's main menu: rock frame, panel with the figures, the game's
     logo, gems, leaves, vine and mushrooms, with Play, Settings,
     Patches, Tools and Other projects on the game's button pictures where its first five
     buttons are and Quit where its Exit is, and the line with system,
     architecture, revision and the game edition where and as the game
     writes its copyright: small, yellow, with a black shadow. Settings, Patches and Tools are the game's
     empty panel with the title on its plate, the same size as the main
     page, with the game's wooden bars as buttons. The windows above a
     page (translating, an error, the languages, the other projects) are the game's
     parchment scroll: its roll, the sheet below its hanger and its rod,
     with dark ink text and wooden bars as buttons. When the pictures
     cannot be read, the pages keep the drawn look described above and
     the windows the drawn scroll.
3. **Packages and CI**: Windows installer and zip done (2026-12-07), and
   the CI (`.github/workflows/build.yml`, after ReSettlered II's; owner,
   2026-12-07: with the nightly): every push to main builds the Windows
   installer and zip, the macOS DMGs, and the Linux AppImage and tar.gz,
   and replaces the pre-release "nightly" with them; a tag `v*` makes a
   release (`packaging/release-notes.md`). macOS (2026-12-08, owner): a DMG each
   for Apple Silicon and Intel (owner, 2026-12-08; runners `macos-15`
   and `macos-15-intel`, SDL3 built for macOS 11), with
   `ReSettlered4.app` (the program in `Contents/MacOS`, `tcc/` and
   `version.txt` in `Contents/Resources`, SDL3 in `Contents/Frameworks`,
   signed ad hoc) and `clang/` in place of `gcc/`: Homebrew's clang and
   ld64.lld with their libraries (`tools/clang-bundle.sh`), which link
   the hot module with `-undefined dynamic_lookup` against a
   `libSystem.tbd` stub that `module_build_hot` writes, as a Mac without
   Apple's tools has no SDK; `-isysroot` points at `tcc/` so clang never
   looks for one. The page then says "Clang is optimizing". It updates
   itself from the release's DMG
   as ReSettlered II does. Android is left out until ReSettlered IV runs
   there. The first run (2026-12-07) passed in about
   2.5 minutes; the nightly's Windows zip starts on Windows 11 with a clean
   revision. `make dist` runs `tools/package.sh`, which stages the player
   program, SDL3, `tcc/`, `gcc/`, `README.txt` and `licenses/`. The
   bundle contains only ReSettlered IV and its dependencies. The Windows
   zip and installer take the same staging folder. Linux gets an AppImage
   (`packaging/linux/resettlered4.desktop`, `appimagetool` with
   `APPIMAGE_EXTRACT_AND_RUN=1`) and a tar.gz with SDL3 in `lib/`, each
   for x86_64 (runner `ubuntu-22.04`) and arm64 (`ubuntu-22.04-arm`,
   since 2026-12-08); the files say `linux-aarch64`, what `uname -m`
   prints there, as the macOS files follow theirs (owner, 2026-12-08;
   v1.0.1 was first built as `linux-arm64`), and the
   updater takes the one of its own architecture. The package build compiles and links a small
   module with the bundled GCC before archiving. The exact toolchain
   sources are listed in `licenses/gcc/sources.txt`. A local Aurora/Fedora
   45 tar.gz built `hot.so` on first start and reused it on the next
   headless run. The updated CI builds still need testing. The
   installer (`packaging/windows/installer.iss`, after ReSettlered II's)
   installs for the current user without administrator rights into
   `%LOCALAPPDATA%\Programs\ReSettlered4`, German or English after the
   Windows display language, dark with the pictures from `tools/logo.py`,
   a Start menu entry and an optional desktop icon; uninstalling asks
   before it deletes the data folder `%APPDATA%\ReSettlered4`, a silent
   uninstall keeps it. Tested on Windows 11: the package from its folder
   (first start, translation, TinyCC, the game starting), and a silent
   install, the installed program, and a silent uninstall that left
   nothing behind but the data folder. Not looked at yet: the wizard's
   pages on screen.
5. **The optimising compiler in the background** (roadmap 5).
6. **Updates** (built 2026-12-07; tested on Windows and Linux against a stand-in,
   not yet against GitHub): `runtime/update.c`, after
   ReSettlered II's. A look at every start of the launcher, a line and
   buttons on the main page, a page with the download's progress (owner, 2026-12-08: MB loaded of all, percent, MB/s and the time left, from a rate smoothed over half seconds), and
   the launcher quits once the new version takes over. Settings has
   "Updates: stable / nightly / off", Tools "Check for updates".
   - The channel (owner, 2026-12-07): unless the player chose one, a
     package follows where it came from. `tools/package.sh` writes its
     version into `version.txt` beside the program: `v0.1.0` follows the
     releases, `nightly-...` (and a tag with a hyphen) the nightly. A
     program without `version.txt`, built from the source, never looks
     (Tools says git updates it).
   - The launcher reads the channel's release through the GitHub API
     (`releases/latest` or `releases/tags/nightly`) and the line the CI
     writes into its notes, `<!-- resettlered-build sha=... time=...
     version=... -->`: a commit other than its own and made later
     (`rt_revision_time`) is newer. The system's `curl` fetches, as a
     background process, which opens no console window and gives no exit
     code, so curl writes its result and its error into files in
     `<data folder>/update/`.
   - Windows: the installer runs with `/SILENT /RELAUNCH=1` over the
     installed program and starts it again (`installer.iss`, the
     `Relaunch` check). Only a program the installer put there updates
     itself (`unins000.exe` beside it).
   - One button, Update (owner, 2026-12-08: the release's page as a
     second button told the player nothing; until then Linux offered
     both). Linux: when running as an AppImage (`$APPIMAGE`) in a
     writable directory, Update downloads the new AppImage next to it as
     `.update`, makes it executable, renames it over the old one and
     starts it. From an unpacked tar.gz where the package's folder and
     the one above it can be written, Update downloads the tar.gz,
     unpacks it into `.<folder>.update` beside the program's folder,
     swaps the folders (`<folder>.old` keeps the old version) and starts
     the new program. The next start removes both leftovers
     (`update_tidy`).
   - A zip on Windows, or a Linux location this user cannot write: Update
     opens the release's page with the download.
   - A build older than the one that ran last says so once ("Older
     version", with both dates; `last_build` in `settings.ini`), as in
     ReSettlered II.
   - Tests: `S4R_UPDATE_URL` points the launcher at a stand-in, a folder
     with `releases/latest` and `releases/tags/nightly` and `file://`
     URLs in them; test scripts look only with it. Tested so on Windows
     (offscreen): the line and both buttons on the main page, Update
     downloading and starting the stand-in installer with the arguments
     above, the launcher quitting.
7. **The game's pictures** behind the pages, and the Patches page inside
   the game (built 2026-12-07; owner then: only Patches, no settings page
   in the game). Since 2026-12-08 (owner) the button above Exit in the
   game's main menu (`patches/s4/menu.c`) says ReSettlered IV and opens
   ReSettlered IV's menu: Settings, with what applies at once (Show
   frame rate and VSync, the same buttons as on the launcher's Settings
   page; VSync is the `vsync` setting, on unless switched off, applied
   with `video_apply_vsync`), and Patches, the page described here; the
   gem leads back from each page to the menu and from the menu to the
   game. The button calls `video_game_menu`, which hands the game's
   window and renderer to `launcher_game_menu`: `ui_attach`
   draws on them without the logical presentation, the page runs its
   own loop and lets the game's other threads run between frames, and
   the game's last frame comes back when the page is left with the gem
   or Escape. Both builds link the launcher's code for it. In the game a
   change applies at once; a patch read only at the start (`skip_intro`,
   `at_start` in `runtime/patchlist.h`) brings "takes effect when the
   game starts again" and Restart now on its sheet: the game ends with
   code 75 (`RT_EXIT_RESTART`) and the launcher starts it again, or
   without the launcher the program starts itself with its command
   line.
8. **The GOG installer as a source** (built 2026-12-08; owner's wish of
   2026-12-06): besides an installed game folder, the first start and
   Tools ("Unpack a GOG installer…") take GOG's offline installer,
   `setup_the_settlers_4_gold_2.50.1516_v2_(30536).exe`, in the system's
   file dialog, which opens in the Downloads folder.
   `runtime/inno.c` reads its Inno Setup headers (LZMA, with the LZMA
   SDK's decoder in `third_party/lzma`), follows GOG's script calls to
   the game's 513 files and their parts, inflates each part (tinf,
   `third_party/tinf`), checks every part and file against the MD5 the
   installer names, and writes them below `game/` in the data folder,
   which becomes the game folder; the translation follows at once. The
   page shows "Unpacking the game" with the megabytes and a bar. The
   format and the evidence: docs/game-notes.md, GOG offline installer.
   A file that is no Inno Setup installer, another Inno version, an
   encrypted installer, `.bin` parts or a compressed chunk stop with
   the reason in the error window; a failed unpack at the first start
   goes back to the first scroll. `runtime/elsewhere.c` finds a copy
   other launchers installed: Heroic's `gog_store/installed.json`
   (`install_path`; under `%APPDATA%\heroic`, `~/Library/Application
   Support/heroic`, `$XDG_CONFIG_HOME/heroic` and its Flatpak's
   `~/.var/app/com.heroicgameslauncher.hgl/config/heroic`) and Lutris's
   `lutris/games/*.yml` (`exe:`, relative ones from `prefix:`) under
   `$XDG_CONFIG_HOME` and `$XDG_DATA_HOME`, each folder taken when it or
   the one above holds `Exe/S4_Main.exe`. Tested on macOS (2026-12-08,
   `SDL_VIDEO_DRIVER=dummy`): the first
   scroll with and without a Heroic entry, GOG installer… with the real
   installer (723 MB in about 14 s, all MD5s right, then the
   translation and the main page from the unpacked copy's pictures),
   S4_Main.exe chosen as an installer (the error window), and Tools.
   Not tested: the system's file dialog, Windows and Linux, Lutris and
   the real Heroic.
