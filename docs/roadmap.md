# Roadmap

Milestones in order. Each ends with the game getting further than before
and the docs saying how far.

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

Reached: the game runs its start-up, sound start (without a device),
loads its graphics and shows the main menu, rendered frame after frame
in its main loop (`docs/game-notes.md`, Start-up, steps 1 to 16).

## 4. Input and the menus: in progress

Done: mouse and keyboard reach the game's window; the patch
infrastructure and the switchable software-rendering patch; a free game
on "Aeneas" starts from the menus (Single Player, Map Settings, Game
Settings, briefing) and runs, drawn by the game's software renderer at
1280x1024 (tested with `--click`, checked by screenshot). Keyboard input
is not tested yet.

Next:
- playing on the map: scrolling, selecting, building; keyboard tested;
- the other menu screens (campaigns, load game, options);
- the language from the host locale with a command-line override,
  English as fallback (owner's decision).

## 5. Sound and video

Miles (`mss32.dll`) and Bink (`binkw32.dll`) are translated; what they
call underneath (`DSOUND`, `waveOut`) goes to SDL audio. Both need guest
threads first: cooperative ones, switched where Windows blocks (owner's
decision). The intro and campaign videos.

## 6. A whole game

Saving and loading, the campaigns, stability.

## 7. Patches and ports

Switchable patches and mods on top of the original code (as in ReSettlered
II), Linux and macOS builds and their packaging.

## Known gaps

- 9.9% of `S4_Main.exe`'s code bytes are not reached by the analysis,
  and about half of `MapAccess.dll`'s (coverage per module in
  `docs/architecture.md`). Some is data in `.text`, some unreferenced
  functions; `gen/analysis.log` lists the gaps.
- Code page 1252 is treated as Latin-1 (0x80 to 0x9f differ), except in
  GDI text.
- No threads; critical sections do nothing. No sound: DirectSound reports
  no device.
- `mp3dec.asi` (the music decoder) is only 48% covered, so music will
  find missing code.
- Direct3D 7 has a device but draws nothing; any drawing call stops.
- The menu shows English labels although the game is told German; not
  understood yet (`docs/game-notes.md`, Open questions).
