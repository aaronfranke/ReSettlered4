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

## 2. Exceptions and the game's DLLs

- Translate the game's own DLLs: `BB_Support`, `EventEngine`, `GfxEngine`,
  `GuiEngine2`, `SoundEngine`, `VideoEngine`, `MapAccess`, `EconomyAI`,
  `MapGenerator`, `S4_BBGCClient`, and `MSVCIRT`.
- SEH: `RaiseException` walks the `fs:[0]` chain and calls the handlers
  (`__CxxFrameHandler`, `_except_handler3`), `RtlUnwind` unwinds. With
  translated MSVCRT this makes C++ `throw`/`catch` work.
- Registry (`ADVAPI32`): the game's keys from `docs/game-notes.md`,
  answered from a settings file in the user folder.

## 3. A window

SDL3 platform layer, `USER32` (window, messages, dialogs) and `GDI32`
as far as the game uses them, `DirectDraw` in software mode
(`PureSoftwareMode`), so the main menu appears.

## 4. Input and the menus

Mouse and keyboard through `EventEngine`'s message pump, the menus
working, starting a single-player map.

## 5. Sound and video

Miles (`mss32.dll`) and Bink (`binkw32.dll`) translated or replaced (open
decision), `DSOUND` on SDL audio, the intro and campaign videos.

## 6. A whole game

Threads for the middleware, saving and loading, the campaigns, stability.

## 7. Patches and ports

Switchable patches and mods on top of the original code (as in ReSettlered
II), Linux and macOS builds and their packaging.

## Known gaps

- 12.5% of `S4_Main.exe`'s code bytes are not reached by the analysis.
  Some is data in `.text`, some unreferenced functions; `gen/analysis.log`
  lists the gaps.
- MMX instructions are not translated (54 sites); `cpuid` reports a CPU
  without MMX so the game should not use them.
- Code page 1252 is treated as Latin-1 (0x80 to 0x9f differ).
- No threads; critical sections do nothing.
