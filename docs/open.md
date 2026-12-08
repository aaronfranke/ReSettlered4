# Open work

The roadmap as a checklist: `[x]` done, `[ ]` open. `docs/roadmap.md`
has the reasons and the measurements, `CONTINUATION.md` the state and
how to pick the work up. The owner decides the order; the first section
is the current one. Tick a box in the commit that finishes it.

## Now: the compiler (milestone 5, owner's order of 2026-12-07)

- [x] Why `mp3dec.asi` took half of TinyCC's time on the laptop: not
      reproduced on the desktop (4 to 11 %); `MusicEnabled = 0` only mutes
      the music stream (`docs/tests/performance.md`, Desktop)
- [x] TinyCC's memory, stack and x87 helpers as macros: 25 to 44 fps in a
      game on Windows
- [x] x87 registers as `double` on every host (owner): Linux 30 to 37 fps
- [x] The hot list: measured with `--profile`, `"hot"` in the configs,
      jump targets taken in by the recompiler, `gen/hot/`
- [x] The hot module: gcc builds it, the TinyCC program loads it; GPU
      path as fast as gcc (`docs/tests/performance.md`, The hot list)
- [x] The program builds the module with the gcc beside it
      (`module_build_hot`, three quarters of the cores), the launcher's
      translation step shows it with a bar; `tools/gcc-bundle.sh`
- [x] Log levels as in ReSettlered II (launcher Settings, `-v`)
- [x] `tools/package.sh`: bundle GCC into the Windows staging folder for
      the zip and installer, and into the Linux tar.gz
- [x] Copy GCC and dependency notices into `licenses/gcc/` and list the
      exact source downloads in `sources.txt`
- [x] Configure CI to bundle MSYS2's GCC on Windows and GCC 11 on Ubuntu
      22.04. Compile and link a small module before archiving each package.
- [x] Local Linux tar.gz on Aurora/Fedora 45: the first headless start
      builds `hot.so`, the next loads the same file and reaches a free
      game. The offscreen launcher also builds and starts the game.
- [x] The gcc step's title and line ("Optimizing the game", "GCC is
      optimizing the translated game"), seen offscreen on Linux in both
      languages
- [x] Windows: gcc without console windows (`host_run_hidden`). The owner
      translated again on Windows (2026-12-07): no console window opened,
      and `gen/hot/hot.dll` was built (12 cores, 6.2 s)
- [ ] Run the updated Windows and Ubuntu 22.04 CI jobs
- [ ] Installer test with `gcc/`: install, the first start builds
      `%APPDATA%\ReSettlered4\gen\hot\hot.dll`, play, uninstall clean
- [ ] Antivirus programs (Windows Defender first) on the freshly built
      module in the data folder
- [ ] The laptop again with the current build (Intel, Linux)
- [ ] Software renderer: the mix stays about 15 % behind gcc; cause open
      (a guess: the module reaches `cpu` through a register)
- [ ] The hot list from more situations: a long game, campaigns, many
      settlers, fights, the other menus (`--profile` on the TinyCC build
      without the module, then `tools/hotlist.py 0.99 REPORTS...`)
- [ ] Whether TinyCC's compile of the rest (about 5 s at every start) can
      be cached once, as the owner asked
- [x] `tools/hot-module.sh` links again on Windows: since `e4cb52d`
      `link.c` brings its own `DllMainCRTStartup`, which the script's link
      with the C runtime had twice. It now uses `module_build_hot`'s flags
      and libraries and reads the import lists from `module_tcc.c`. Tested
      on Windows: built in 6 s, the TinyCC build loads it, 111 to 124 fps
      at 1280x1024
- [ ] Linux with a real graphics driver: package, launcher, module as
      `hot.so`; WSL's software Vulkan (lavapipe) crashes at about 55 fps on
      the GPU path, with gcc's build as well

## Milestone 4: playable single player

- [x] Mouse and keyboard reach the game's window; right-button scrolling
- [x] Patch infrastructure; free games start and play
- [x] Saving and loading; the first missions of the campaigns, the Add On
      and the Mission CD start
- [x] The game language: the copy's `Config/MiscData1.cfg` decides it, the
      launcher's setting switches it (`game_language`)
- [x] The "reinstall the game" message on a campaign: fixed by the user
      folder, confirmed by the owner (2026-12-07)
- [x] Exit on the GOG copy with no demo page and handle cursor cleanup
      after the game window closes
- [ ] The other menu screens (options, statistics, the end of a game)
- [ ] A campaign mission played to its end
- [ ] Keyboard in a game: shortcuts, typing a name

## Milestone 6: sound, music and video

- [x] Cooperative guest threads, DirectSound on SDL audio, Miles, music,
      Bink videos with sound
- [ ] The campaign videos
- [ ] The volume sliders react late

## Milestone 7: hardware renderer

- [x] The game's Direct3D 7 path on the graphics card through SDL_GPU,
      the default, software as the fallback
- [x] Tested with Direct3D 12 and Vulkan in a window, scrolling, the
      small view's zoom, the first Roman mission
- [x] Draw the drag-selection outline on the card without downloading
      the scene each frame
- [ ] Check drag-selection frame times on a physical GPU in a game window
- [ ] Metal (needs a Mac)
- [ ] More maps and missions on the card
- [ ] Does the game draw settlers between simulation ticks, or does a
      higher frame rate only smooth scrolling?

## Milestone 8: a whole game

- [ ] All campaigns, the Mission CD and the Add On played through
- [ ] Long games without a stop; performance on a full map
- [ ] The editor, if the owner wants it

## Milestone 9: ReSettlered features

- [x] `drag_scroll` and `drag_board` (grabbing the map with the right
      button)
- [x] The Patches page in the launcher
- [x] `skip_intro` on the launcher's Patches page, off by default: none
      of the three startup videos, both logos included. Tested headless
      on Linux: gcc build on, no `.bik` is opened, the main menu is up at
      8 s and the first Roman mission starts; off, all three play;
      TinyCC build on, main menu without a video. The Patches page
      offscreen in English and German.
- [x] `no_render_mix`, always on (first a patch, on by default): objects on the card whenever the
      landscape is. Tested headless on the laptop (gcc build, fresh data
      folder, a free game): on, `ObjectHardware = 1` saved and 360 to 384
      fps; off, the game's own mix and 5 fps; both drawn alike
- [ ] The mix itself faster: GfxEngine locks its 3D surface every frame
      (0x18c04924) and the runtime reads it back from the card (owner,
      2026-12-07: later)
- [ ] The in-game graphics options (the computer icon in the side panel;
      state, context and what is open in `docs/graphics.md`)
      redesigned, together with modern resolutions (owner, 2026-12-07):
      the game's own panel rebuilt (our own window over the game if that
      fails); the monitor's modes plus 800x600 to 1280x1024; fullscreen,
      borderless window and window; one renderer switch (card or
      software) with texture quality and filtering. A probe showed that
      GfxEngine and the game's GUI take 1920x1080 (`docs/game-notes.md`,
      Graphics options). The owner's layout (2026-12-07): three
      resolutions visible as radios with arrows up and down to page
      through the monitor's modes, then the display mode (fullscreen,
      borderless, window), then the renderer with texture quality and
      filtering; resolution and display mode take effect with an Apply
      button, the rest at once as before. The steps:
  - [x] 1. The resolution from the settings (`display_width`,
        `display_height` in `settings.ini`): GfxEngine's mode 3 becomes
        that size (hook at 0x18c106c7), `Screenmode` stays 3, so with the
        patch off the game is at 1280x1024 as it shipped. Tested headless
        on the laptop: a free game at 1920x1080, 150 to 158 fps; with
        `modern_display=0` at 1280x1024
  - [x] 2. The display modes in `runtime/video.c` (`display_mode`):
        exclusive fullscreen in the chosen mode, borderless desktop
        fullscreen, a window; the monitor's modes from SDL
        (`video_display_modes`). Unset, the window behaves as before.
        Run through SDL's offscreen driver in all three modes without an
        error; not yet seen on a real screen
  - [ ] 2b. The owner tries the three display modes on a real screen
        (`--set display_mode=0`, `1`, `2`)
  - [x] 3. The panel's layout: dialog 0x24 rewritten when the GUI set is
        loaded (hook at 0x4c6333), with six more controls (two arrows,
        the third display mode's radio and label, Apply as the set's thumb
        up with a label) in a copy of the set in guest memory, their ids
        the first six the set does not use; the repurposed radios lose the
        game's tooltips. Seen in a headless game (Romans)
  - [x] 4. The panel's logic: labels (`f_00565150`), refresh
        (`f_00564dd0`) and clicks (0x565446). Tested headless: paging
        (with four invented modes in a throwaway build), choosing a row
        and a display mode, Apply (`settings.ini` and `Screenmode = 3`
        saved), the renderer switch (both engines to software and back);
        the TinyCC build opens the same panel (its patches need the new
        runtime functions in `exports[]` of `module_tcc.c`)
  - [x] 4b. The size at once in a running game (owner, 2026-12-07: at
        once, the next map if that fails). The game does it itself
        (`RebuildRenderEnvironment` makes GfxEngine again with
        `SetDisplayMode`); it failed because the runtime's
        `EnumDisplayModes` gave no pixel format, so
        `CheckRenderConfiguration` refused every mode. Fixed in
        `runtime/win32/ddraw.c`; Apply goes on as the game's mode 3 radio
        (0x5655b8). Tested headless on Windows: down, up, to 1920x1080
        (throwaway mode), in software, with the patch off, in the TinyCC
        build
  - [ ] 4d. The size at once on a real screen, in each display mode, and
        loading a saved game afterwards
  - [x] 4c. GuiEngine keeps a pointer to the set and copies nothing; the
        patch frees its copy of the last map once GuiEngine has the next
        (`guest_free`). Tested headless with two maps in one run. The
        game never frees its own buffer of the set (0x7b875c), as before
  - [x] 5. The strip below the side panel above 1024 lines (owner,
        2026-12-07, after the tiled texture looked bad: the last box
        grows): the small view's box reaches the screen's bottom, its
        frame's sides repeated where they match best, the view as much
        taller (`docs/graphics.md`, The strip). Tested headless at 1080,
        1440 and 2160 lines, in software, after size changes in a game,
        with two maps in one run, in the TinyCC build
  - [ ] 5b. The grown box on a real screen; the magnifiers and the
        crosshair with a taller view
  - [x] 6. Texts in the other languages (owner, 2026-12-07: Claude
        translates): all the game's languages the runtime shows, in their
        code pages; seen in French, Spanish, Polish, Hungarian, Czech
  - [ ] 6b. The game's words for low and high texture quality are too
        wide for their line in Polish and Hungarian; the translations by
        native speakers; Finnish and Russian not seen
  - [ ] 7. Tests in every people's GUI set: the panel's controls and
        logic found and placed in all four (Vikings, Mayas, Trojans by
        forcing their set at 0x4c6292 in a Roman game, a throwaway test);
        the Viking and Maya backgrounds were garbled then, the original
        panel's just as much, since a Roman game has not loaded their
        pictures. Open: a look with each people played
- [x] The launcher's Patches page in pages of four, turned with the gems
      of the bar as on the game's own pages (owner, 2026-12-07): the left
      gem goes back a page or to the main page, the right one only where
      another page follows, the page count in the oval. Tested offscreen
      (German): on, back, back to the main page. Settings and Tools go
      back with the left gem too, tested offscreen. Not tested: the drawn
      look without the game's pictures (Back and Next buttons there)
- [x] ReSettlered IV's line on the game's main menu, one line above the
      game's copyright and in its style, as in the launcher and as
      ReSettlered II's `name.c` (owner, 2026-12-07): now `patches/s4/menu.c`
      adds a copy of the copyright control to dialog 0 of the menus' set at
      `IGuiEngine::Init` and fills it after `f_0053f1d0`. Seen in the
      German main menu, headless
- [x] `no_render_mix` and `modern_display` always on, off the Patches
      page and without keys in `settings.ini` (owner, 2026-12-07: off, the
      game broke on a modern screen). Built; the owner tests
- [x] The Patches page inside the game (owner, 2026-12-07: only Patches,
      no settings page in the game): a Patches button above Exit in the
      game's main menu opens the launcher's Patches page in the game's
      window (`patches/s4/menu.c`, `video_patches_page`). A patch read only
      at the start (`skip_intro`) shows "takes effect when the game starts
      again" and Restart now (owner's choice): the game ends with code 75
      and the launcher starts it again; without the launcher it starts
      itself. Tested headless and offscreen: the button above Exit, Exit
      with its wood, a click opens the page. Open: the owner's test on a
      real screen, the restart
- [x] ReSettlered IV's menu in the game (owner, 2026-12-08): the button
      says ReSettlered IV and leads to Settings (Show frame rate, VSync,
      applied at once) and Patches; VSync on by default against tearing.
      Built; not tried in a window yet, the owner tests
- [ ] With all twelve rows of the column in use (menu state 15) there is
      no row for Patches and the button stays hidden
- [x] The Patches page on the game's parchment, in ink (owner, 2026-12-07:
      the small lines were hard to read on the moss): as many patches a
      sheet as fit, the gems turn the sheets. Seen offscreen in English
- [x] The menus at the chosen size: the 800x600 menus are scaled into
      the chosen size, so fullscreen does not switch modes and the window
      keeps its size between menu and map; scaled with SDL's pixel art
      mode (owner, 2026-12-07). Built; the owner tests on a real screen
- [x] A build from uncommitted changes translates once after each build,
      no longer at every start (the program file's time in the stamp)
- [ ] Scrolling with the keyboard and the middle button
- [ ] Modern resolutions and window modes (a patch to the mode lists;
      GfxEngine's mode callback at 0x18c100a0)
- [ ] Maybe a language choice inside the game, as a patch
- [ ] More as the owner decides

## Milestone 10: releases and ports

- [x] The program translates the player's copy; the launcher window in the
      look of Siedler IV
- [x] Other projects on the launcher's main page: a window with
      ReSettlered II and "Open on GitHub", as ReSettlered II has it for IV
      (seen offscreen in both looks and languages; the link itself not
      clicked in a test)
- [x] Windows package, zip and installer (`make dist`); CI with the
      nightly pre-release and releases for `v*` tags
- [ ] The installer's wizard pages looked at on screen
- [ ] The Ubuntu 22.04 CI AppImage and tar.gz run with a real Linux
      graphics driver
- [x] Linux arm64: AppImage and tar.gz named `linux-aarch64` (owner,
      2026-12-08; v1.0.1 was first built as `linux-arm64`)
      (`tools/package.sh`, CI runner `ubuntu-22.04-arm`), the updater
      takes its own architecture's file (`runtime/update.c`). Built,
      packaged and run headless in an arm64 Ubuntu 22.04 container under
      qemu: translation, `hot.so` from the bundled GCC, TinyCC, the logo
      videos and the main menu (software rendering)
- [x] The CI's arm64 job on `ubuntu-22.04-arm`: built and packaged for
      v1.0.1, the bundled GCC's test module included
- [ ] Linux arm64 on real hardware with a graphics driver
- [x] Linux AppImage packaging (`packaging/linux/resettlered4.desktop`,
      `tools/package.sh`, CI) and self-update via `$APPIMAGE`
      (`runtime/update.c`)
- [x] Updates from the GitHub releases, as in ReSettlered II
      (`runtime/update.c`, docs/launcher.md step 6): the channel the
      package came from, Windows through the installer, Linux by replacing
      `$APPIMAGE` or swapping the tar.gz's folder, the release's page
      otherwise. Tested against a stand-in on Windows, and on Linux for
      both AppImage and tar.gz (`run()` drops `BACKGROUND` on POSIX so
      `SDL_WaitProcess` returns)
- [ ] Updates against the real GitHub releases, on Windows (installer)
      and on Linux (AppImage and tar.gz), by the owner
- [x] The GOG offline installer as a source (owner, 2026-12-08: own C
      reader, `runtime/inno.c`; into `game/` in the data folder; a copy
      Heroic or Lutris installed offered at the first start,
      `runtime/elsewhere.c`). Unpacked, translated and shown on macOS
      with the real installer (docs/launcher.md step 8)
- [ ] The GOG installer and the found copy on Windows and Linux: the
      system's file dialog, Heroic and Lutris for real, by the owner
- [ ] Other builds of GOG's installer (`.bin` parts, compressed chunks,
      another Inno Setup version) when one turns up: each stops with the
      reason today
- [ ] macOS
  - [x] Builds on Apple Silicon: `runtime/host_posix.c` defines
        `_XOPEN_SOURCE` and `_DARWIN_C_SOURCE` there for the ucontext
        coroutines (2026-12-08); the TinyCC build plays the intro and
        reaches the main menu headless, also from the packaged app
  - [x] DMG with `ReSettlered4.app` (`tools/package.sh`,
        `packaging/macos/Info.plist`), built by the CI for arm64 and,
        on `macos-15-intel`, x86_64 (owner, 2026-12-08); updates
        from the DMG as in ReSettlered II (`runtime/update.c`)
  - [ ] A real window: Metal through SDL_GPU, sound, input, a game played
  - [ ] The packaged app on a Mac without the Xcode tools (TinyCC there)
  - [ ] The first CI run of the macOS job, and an update from one DMG to
        the next
  - [x] A compiler for the hot module (owner, 2026-12-08: clang in the
        package): Homebrew's clang and ld64.lld in `clang/`
        (`tools/clang-bundle.sh`), linked with `-undefined dynamic_lookup`
        and a `libSystem.tbd` stub the program writes. Built, loaded and
        run with Apple's clang and ld in its place on the owner's Mac
  - [ ] The bundled clang and lld themselves: the CI's smoke test, then a
        Mac without Apple's tools (Gatekeeper on the tools inside the app)
  - [ ] The Intel DMG run on an Intel Mac (never tried; TinyCC's x86-64
        Mach-O target)
- [ ] Android, experimental (as in ReSettlered II: TinyCC only)

## Milestone 11: multiplayer (after Android, optional)

- [ ] LAN games over the game's own Winsock code
- [ ] A microphone for the voice chat (reports no device today)

## Known gaps

- [x] Coverage counts code only: padding and data in the code sections
      are left out (`S4_Main.exe` 96.9 % instead of 90.3 %)
- [ ] Coverage: 52 KiB of `S4_Main.exe`'s code not reached, 82 bytes of
      it named by a pointer in the data; `MapAccess.dll` and
      `SaveGameAccess.dll` about half, 8.4 KiB of functions in each that
      nothing calls (`docs/coverage.md`)
- [ ] Code page 1252 is treated as Latin-1 outside GDI text
- [ ] Typed text (`WM_CHAR`) is 1252 only; Polish, Czech and Hungarian
      need 1250
- [ ] Korean, Chinese, Hebrew, Japanese and Thai need fonts and code pages
- [ ] The FPU's precision control is not modelled (the game runs at 24
      bits, `docs/game-notes.md`, FPU mode)
- [ ] A fresh user folder without `Config/GameSettings.cfg` in the game
      folder gets hardware landscape with software objects, the slow mode
- [ ] `Gfx\0.p24` is missing in the GOG copy (the game logs it and goes on)

## Open questions

- [ ] Does the GOG `S4_Main.exe` still check for a CD, and where?
- [ ] When does `SoundEngine` call `DirectSoundEnumerateA` (DSOUND #2)?
- [ ] The formats of `gfx.lib`, `game.lib`, the `.gfx` and index files,
      `.snd`, `.map`
- [ ] Do loose files in `Config\`, `GameData\`, `Menu\` and `Script\`
      override the copies in `game.lib`?
- [ ] Readable names in the generated code (demangled exports, RTTI
      class names, a names list per config): the owner to decide
