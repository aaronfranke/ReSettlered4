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

1. Install (Windows installer, later a DMG and an AppImage) and start
   ReSettlered IV.
2. First start: choose the Siedler IV folder. The recompiler checks every
   module against the configs' sha256, so another version or a modified
   file is refused with a message.
3. The program translates the game into `gen/` in the data folder and
   starts it. The game stays where it is installed and is only read;
   saves and settings go to the data folder.
4. Afterwards: play, settings, patches, change the game folder, open the
   log.

## Decisions

- **The game stays in place** (owner, 2026-12-06). ReSettlered II copies
  its 40 MB game into the data folder; Siedler IV has 729 MB, and the
  runtime already only reads the game folder. The launcher remembers the
  folder; if it disappears, the player chooses it again.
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
  and a zip for Windows, later a DMG for macOS and an AppImage for Linux,
  built by GitHub Actions.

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
   translation. A build from uncommitted changes (`+` in its revision)
   translates at every start. The configs come along in `tcc/config/`.
   Measured: translating 6.2 s, compiling 3.6 s, so about 10 s from
   start to the game's first window. The log goes to `resettlered4.log`
   in the user folder (the run before in `resettlered4-previous.log`),
   and a stop opens a message box with the message and the log's path,
   except headless. On Windows, `libiconv-2.dll` must lie next to
   `SDL3.dll`: found through PATH instead (Git's, say), it garbled the
   command line SDL built for the translating process.
2. **Launcher window** (next): the program started without `-g` opens
   it. First start (game folder, translation with progress), main page
   (Play, Settings, Patches, Tools, Quit), the game as a process of its
   own, errors in a window above the page.
3. **Settings, Patches and Tools pages.**
4. **Packages and CI**: Windows installer and zip first.
5. **The optimising compiler in the background** (roadmap 5).
6. **Updates** from the GitHub releases, as in ReSettlered II.
7. **The game's pictures** behind the pages, and the Patches page inside
   the game.
