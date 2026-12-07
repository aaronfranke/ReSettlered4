# ReSettlered IV

Static recompiler for Die Siedler IV Gold (GOG, `S4_Main.exe` 2.50.1516,
Visual C++ 6.0, Win32 with DirectX): the game's x86 code and that of the
DLLs it ships is translated to C before the build and linked with a native
runtime that provides Win32, DirectX and the rest of the platform. Start
with `docs/README.md`.

@.claude/memory/MEMORY.md

The files linked there are the project memory carried between machines
(`.claude/memory/`). Claude Code's own memory for this checkout lives under
`~/.claude/projects/<path>/memory/`; on a new machine, copy
`.claude/memory/*` there, and copy back what changed before committing.

## Rules

- No emulation of any kind: no Wine, no DOSBox, no CPU interpreter as the
  way the game runs. Game code is recompiled; Win32, DirectX and the
  hardware are native C in `runtime/`. An interpreter or tracer is fine as
  a debugging tool only.
- No rewritten game logic. Fixes and features are small patches on top,
  switchable, with the original behaviour kept available.
- Never commit game files or anything derived from them: `orig*/`, `gen/`,
  `build/`, the game's executables, DLLs and data (see `.gitignore`), no
  extracted assets, no screenshots of its artwork, no maps or music. Every
  player supplies their own copy. Game directories inside the checkout are
  named `orig*` so git ignores them.
- Commit only when the owner asks. Commit messages are one line describing
  the change, with no body and no trailers.
- Answer in German. Code, comments, docs and commits are in English.
- In every session, before writing code, comments or docs, load the
  `antislop`, `antislop-copywriting` and `antislop-code` skills (mode
  DURING, saved in `%APPDATA%\antislop\settings.json`), again after a
  compaction. Comments explain why, not what, in a line or two. No em
  dashes or en dashes anywhere (text, code, comments, commits): use
  commas, periods, colons, parentheses or a plain hyphen.
- Product decisions are the owner's: ask them as multiple choice first,
  with a recommendation.
- Never guess an address or a structure: find it in the binary, write it
  into `docs/game-notes.md`, then use it. Game-specific addresses go into
  `config/*.json` (one file per module and version, matched by sha256),
  never into `runtime/`. Addresses in docs and comments are the GOG
  version's.
- Missed code must be loud: a guest call or jump to an untranslated address
  or a missing import stops with the address and the import's name, so the
  config grows by evidence.
- Code stays portable: Windows and Linux first, then macOS. Android comes
  much later, the way ReSettlered II does it (`../ReSettlered`, its
  `android/` and `docs/android.md`); nothing should close that door.
- Tests use a scratch user directory (`--user-dir` in the scratchpad), never
  the owner's real data and never the game folder: the runtime only reads
  the game directory.
- Look at screenshots before calling a visual change done. Report what was
  tested and what was not.
- Keep `docs/`, `README.md`, this file, `CONTINUATION.md` and
  `.claude/memory/` current in the same commit as the change. Always,
  including `docs/coverage.md` (rerun the recompiler for its numbers when
  the analysis or a config changes), every game address found or used
  (`docs/game-notes.md`) and the checklist `docs/open.md` (tick what a
  commit finishes, add what it leaves open).

## Commands

On Windows everything runs in an MSYS2 UCRT64 shell. From another shell:
`MSYSTEM=UCRT64 /c/msys64/usr/bin/bash.exe -lc "cd $PWD && make"` (all cores by default).

```
make                                   # recompile the modules (when recomp/ or config/ change) and build
build/resettlered4 -g orig --headless --user-dir $SCRATCH/user   # run until the first missing piece
python tools/pescan.py orig            # hashes, sections, imports and exports of every PE file
make dist                              # the package for players in dist/ (installer: docs/development.md)
```

`orig` is a junction to the installed GOG game
(`C:\GOG Games\Settlers 4 Gold`), created with
`New-Item -ItemType Junction -Path orig -Target "C:\GOG Games\Settlers 4 Gold"`.
Delete it only with `cmd /c rmdir orig`, which removes the link and
leaves the game alone.
