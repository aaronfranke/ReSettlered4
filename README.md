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

Early. The game and all its DLLs are translated. It starts, its menus
work with the mouse, and a free game on a single-player map starts and
runs (milestone 4 of [docs/roadmap.md](docs/roadmap.md)). Landscape and
objects are drawn on the graphics card through SDL_GPU (Direct3D 12,
Vulkan or Metal), or by the game's own software renderer where there is
no usable card or the player turns `software_render` on. Sound effects,
music and the Bink videos play. Saving, loading and campaign missions
work.

The launcher's Patches page includes an optional Skip intro switch: no
Ubisoft or Blue Byte logo and no opening cinematic, the game starts in
the main menu.

"Resolution and graphics settings", on by default, rebuilds the in-game
graphics panel: every resolution of the monitor, fullscreen, borderless
or a window, and one switch for graphics card or software.

## You need

Your own copy of Die Siedler IV Gold from GOG. This repository contains no
game files and nothing made from them; the build reads your copy and
refuses any other version (checked by sha256).

The Windows and Linux packages include GCC. The launcher uses it to
compile the hot functions when it translates your copy. The package's
`licenses/gcc/sources.txt` lists the exact toolchain sources.

## Build

See [docs/development.md](docs/development.md). In short, with the game
linked as `orig`:

```
make
build/resettlered4 -g orig --headless --user-dir /tmp/s4user
```

## How it works

[docs/architecture.md](docs/architecture.md).

## License

ReSettlered IV is free software under the GNU General Public License 3 or
later ([LICENSE](LICENSE)). The game is not part of it: every player
supplies their own copy.

## Third-party code

Capstone (BSD), stb_truetype (public domain or MIT), the Liberation
Sans and Cinzel fonts (SIL Open Font License 1.1), SDL3's public headers
(zlib) and TinyCC (LGPL 2.1, for the `make tcc` build), each with its
license in `third_party/`. UnifrakturCook (SIL Open Font License 1.1)
draws the logo's R in `tools/logo.py`; the program does not contain it.
