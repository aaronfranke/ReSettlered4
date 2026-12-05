# Continuation

Where the work stands and what comes next. Read `CLAUDE.md`, then
`docs/roadmap.md` and `docs/game-notes.md`. Delete this file when its
points live in the docs.

## State

Milestone 1 is done (not committed yet, the owner decides when). With the
GOG game in `orig`:

```
make
build/resettlered4 -g orig --headless --user-dir SCRATCH/user -v
```

runs `MSVCRT`'s and `MSVCP60`'s entry points, the executable's start-up
and `WinMain` up to opening `Version.txt`, then stops with

```
missing import bb_support!??0CBBFileException@@QAE@HPBD@Z, called from 0x00588fb3
```

## Next

1. Add the game's DLLs to `config/modules.json` (one config per DLL,
   sha256 from `tools/pescan.py`), starting with `BB_Support.dll`. Their
   preferred bases may collide; the recompiler then picks the next free
   slot if the DLL has relocations. Check the coverage the recompiler
   prints and `gen/analysis.log`.
2. SEH in the runtime: `RaiseException` builds an `EXCEPTION_RECORD` and a
   `CONTEXT` on the guest stack, walks the `fs:[0]` chain and calls each
   handler through `guest_call`; `RtlUnwind` calls the handlers with the
   unwinding flag and resets `fs:[0]`. The handler that catches resumes at
   a guest address with a new `ESP`: that needs a way out of the nested
   host calls (the shadow stack already unwinds on a return to an outer
   frame; a `longjmp` to the frame that owns the target may be needed).
   Find out first whether the game catches the `CBBFileException` and
   write it into `docs/game-notes.md`.
3. Then keep running and implementing what stops it, toward milestone 2.

## Decisions on record

- The recompiler is C with Capstone, the build is Make.
- `MSVCRT`, `MSVCP60` and `MSVCIRT` are translated, not replaced.
- Miles and Bink: translate them too, to be confirmed when sound work
  starts.
- Windows and Linux first, then macOS; Android only when the owner asks.
- Patches and mods must stay possible: every function has a weak alias.

## Tools on this machine

MSYS2 UCRT64 (gcc, make, SDL3), Python with `pefile` and `capstone` from
pip for analysis scripts. Scratch files go to the session's scratchpad.
