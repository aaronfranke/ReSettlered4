---
name: project-overview
description: What this project is, its scope, and the owner's standing decisions about how it is built
metadata:
  type: project
---

A static recompiler for Die Siedler IV Gold: the game's PE modules (`S4_Main.exe`, its own DLLs, the shipped Miles, Bink and VC6 runtime DLLs) are translated to C and linked with a native runtime that provides Win32, DirectX and the platform. Its method and repo layout follow ReSettlered II, the same owner's recompiler for Die Siedler II.

Standing decisions by the owner:
- Recompiler in C with Capstone; build with one Makefile (`make` recompiles and builds).
- Miles (`mss32.dll`, `.asi`) and Bink (`binkw32.dll`) are translated like the game, not replaced; revisit only if translating them proves worse once sound work starts.
- MSVCRT, MSVCP60 and MSVCIRT are translated too; only the OS DLLs (KERNEL32, USER32, GDI32, DDRAW, DSOUND, WINMM, ...) are native.
- Runs on Windows, Linux and macOS (Windows and Linux first); Android only when the owner asks. Patches and mods must be possible, as in ReSettlered II.
- Software renderer first: a switchable patch turns LandscapeHardware/ObjectHardware off so the game's own software path draws. Then, right after sound, the game's Direct3D 7 path on the graphics card (SDL_GPU, confirmed by the owner 2026-12-06; shaders precompiled for Vulkan, D3D12 and Metal and committed): the target is 120 to 144 fps at modern resolutions, which the per-pixel software renderer cannot reach. Since 2026-12-06 the card is the default (owner's decision), with an automatic fallback to the software path when SDL_GPU finds no usable card. Editor and multiplayer later.
- ReSettlered II (`../ReSettlered`) is the model for patches and their behaviour (owner, 2026-12-06): camera, Patches page in the menu, defaults. First: `drag_board` (right button grabs the map, on by default).
- Android much later, like ReSettlered II (`../ReSettlered/android`), but before multiplayer; keep the code from closing that door (owner, 2026-12-06).
- Patches can change code inside a function: `MOD_HOOK(addr)` with the place and its allowed targets listed under `"hooks"` in the module config (2026-12-06; first use: the `drag_scroll` patch, owner decided both border and drag scrolling should work).
- `skip_intro` is an opt-in launcher patch. It skips all three startup videos, the Ubisoft and Blue Byte logos included (owner, 2026-12-07: the first version kept the logos, which was wrong). See the startup screen sequence in `docs/game-notes.md`.
- `no_render_mix` is on by default (owner, 2026-12-07): objects on the card whenever the landscape is, because the game's own default for a fresh install is the slow mix. A faster readback for the mix comes later. The in-game graphics options window (the computer icon in the side panel) is to be redesigned together with modern resolutions (owner, 2026-12-07): rebuild the game's own panel (if that turns out bad, our own window drawn over the game instead); resolutions are the monitor's modes plus the old 800x600 to 1280x1024; display modes fullscreen, borderless window and window; one renderer switch (card or software, no mix) plus texture quality and filtering. Layout (owner, 2026-12-07): three resolution radios with arrows to page through the modes, then display mode, then renderer; resolution and display mode take effect with an Apply button. Steps in docs/open.md, Milestone 9.
- Text: GDI fonts are rendered from a bundled Liberation Sans (metric-compatible with Arial, SIL OFL) with stb_truetype, the same on every OS.
- Sound comes through cooperative guest threads (coroutines switched at Sleep, waits, the message queue, timers), so Miles stays recompiled; DirectSound is a software device mixed on SDL audio (works since 2026-12-06: effects, music, Bink videos; the owner heard it on a real device).
- Language: the copy's own (its Config/MiscData1.cfg), or any other language of the copy chosen in the launcher (owner, 2026-12-07: its own setting, apart from the launcher's language).
- License: GPL 3 or later, as ReSettlered II (owner, 2026-12-07).
- Compiling in releases (owner, 2026-12-07, replacing the background build): no compiler while playing. The launcher's visible translation step compiles the measured hot parts with a shipped gcc on about 75 % of the cores (a minute is fine), cached; the cold rest with TinyCC. gcc ships in the Windows and Linux packages (owner chose the package, 2026-12-07; never the system's). Order: mp3dec.asi slowness, profile and hot list, then packaging. Measured: TinyCC draws about 4x slower than gcc. Runtime and patches must keep compiling with both (`make tcc`). The final compiler choice waits for the hardware renderer; a hybrid (only hot code optimised) measured 51 of 75 fps at 13 s of gcc.

**Why:** the original behaviour exactly, no rewritten logic, no emulation.
**How to apply:** follow ReSettlered II's patterns where the platform allows; ask product questions as multiple choice with a recommendation. Technical choices: [[technical-decisions]].
- Launcher and installer pulled forward (owner, 2026-12-06), like ReSettlered II's but in the look of Siedler IV: the game stays in its folder (no copy), the look is drawn by us first and uses the game's pictures later, the Patches page comes to the launcher first. The icon is ReSettlered II's R with IV (tools/logo.py). Later, optional: take the GOG offline installer and unpack it with innoextract. State in docs/launcher.md.
- GCC packaging uses the UCRT64 toolchain on Windows and GCC 11 on Ubuntu CI. `tools/package.sh` checks the bundled compiler and linker before archiving. `licenses/gcc/sources.txt` follows the installed versions. The local Aurora/Fedora tar.gz built and reused `hot.so` headlessly. Updated CI, Windows installation and the Linux graphics driver still need testing.
