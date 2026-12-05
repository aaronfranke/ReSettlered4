# ReSettlered IV

A static recompilation of Die Siedler IV Gold (The Settlers IV Gold, GOG
version, `S4_Main.exe` 2.50.1516). The game's x86 code and that of the
DLLs it ships is translated to C before the build and linked with a
native runtime that provides Win32, DirectX and the rest of the platform.
No emulator, no Wine: the game's own code, compiled for the machine it
runs on.

Goals: Windows, Linux and macOS from one code base, and switchable patches
and mods on top of the original game.

## State

Early. The game starts headless and runs its start-up code until it
needs C++ exceptions and its own DLLs (milestone 1 of
[docs/roadmap.md](docs/roadmap.md)). There is no window yet.

## You need

Your own copy of Die Siedler IV Gold from GOG. This repository contains no
game files and nothing made from them; the build reads your copy and
refuses any other version (checked by sha256).

## Build

See [docs/development.md](docs/development.md). In short, with the game
linked as `orig`:

```
make
build/resettlered4 -g orig --headless --user-dir /tmp/s4user
```

## How it works

[docs/architecture.md](docs/architecture.md).
