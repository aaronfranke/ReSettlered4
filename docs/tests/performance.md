# Performance on a laptop (2026-12-07)

Frame rates of the TinyCC build (`make tcc`, the program for players) and
the gcc build (`make`) on a slower machine than the development desktop,
with the profiler's view of where the time goes.

## Hardware

| Part | |
|---|---|
| CPU | Intel Core Ultra 5 125U: 2 P-cores (up to 4.3 GHz), 8 E-cores (3.6 GHz), 2 low-power E-cores (2.1 GHz), 14 threads |
| GPU | Intel Graphics (Meteor Lake, integrated), Vulkan through SDL_GPU |
| RAM | 16 GB |

The system was Linux on x86-64, where `fpreg` is `long double`
(`runtime/cpu.h`).

## Method

- Code of 2c6eb2f. The first two runs were one pull earlier (a95835c with
  the same fix); the commits in between change the launcher, the game
  language and GDI text, nothing on the measured paths.
- Headless, a fresh `--user-dir` for every run. Where a row names
  settings, `Config/GameSettings.cfg` was written into the user folder
  before the start: the file the game creates, with that value changed.
- A free game on the first map at 800x600. On this machine the main menu
  comes about 28 s after the start (TinyCC), so the chain in
  `docs/development.md` was moved back: `--click MS:300,300` at 3, 5 and
  7 s, then every 3 s up to 28 s, to skip the videos; Single Player at 38000 (630,254), the map at
  43000 (550,420), start at 49000, 56000 and 63000 (700,548). The map runs
  from about 75 s.
- Five `--drag` scrolls from 92 s, `--fps`, `--profile 92000:FILE`,
  `--exit-after 140000`. A sampler read per-thread CPU time, the core and
  the clock every 5 s.

## Results

| Build | Settings | fps in the game | Profile in the game |
|---|---|---|---|
| TinyCC | as the game creates them: `LandscapeHardware = 1`, `ObjectHardware = 0` | 3 to 4 | GfxEngine 71.5 % (0x18c04910 alone 62.7 %), mp3dec.asi 21 %, S4_Main 7 % |
| TinyCC | `ObjectHardware = 1` | 25 to 30 | mp3dec.asi 50 %, GfxEngine 37 %, S4_Main 8.6 %, mss32 3.2 % |
| TinyCC | `ObjectHardware = 1`, `MusicEnabled = 0` | 25 to 30 | mp3dec.asi 50 %, GfxEngine 37 %, S4_Main 8.7 % |
| gcc (`gen/` at `-O1`) | `ObjectHardware = 1` | 370 to 840 | GfxEngine 82 %, S4_Main 13.6 %, mp3dec.asi 2.4 % |

Main menu, TinyCC: 31 fps, mp3dec.asi 51 %, SoundEngine 27 %.

Start of the TinyCC build: translating the copy 4.5 s, compiling `gen/`
2.3 s. `make` for the gcc build (recompiler and `gen/` at `-O1` on all
threads): 84 s.

Screenshots of every run showed the map drawn right. In the gcc run the
view moved much further: `--drag` moves at most one step per pass of the
message loop, so a slow run scrolls less.

## Findings

1. TinyCC's code is the limit, not the hardware. All work runs on one host
   thread at about 100 %, always on a P-core at 4.2 to 4.3 GHz, with no
   thermal throttling. gcc's build is 13 to 30 times faster on the same
   path.
2. With TinyCC, half the time goes to `mp3dec.asi`, Miles' MP3 decoder;
   with gcc it takes 2.4 %. Why this decoder suffers most is open. To
   check: its share of x87 code, the `long double` maths calls that
   `runtime/fpu.h` makes on x86-64 Linux, and TinyCC not inlining
   `static inline` helpers.
3. `MusicEnabled = 0` does not stop the decoding: the same frame rate, the
   same 50 % in `mp3dec.asi`.
4. Hardware landscape with software objects costs most: GfxEngine reads
   the 3D surface back from the card every frame, and its `Lock` loop at
   0x18c04910 takes 62.7 % (`docs/game-notes.md`, The hardware path in
   use). A fresh user folder gets this mode when the game folder has no
   `Config/GameSettings.cfg`: the game then writes
   `LandscapeHardware = 1` and `ObjectHardware = 0`. Seen with a copy whose
   `Config` holds only `MiscData1.cfg`.

## Not measured

- A window: presenting and scaling to the display's resolution.
- The full software renderer (both flags 0).
- Windows on this hardware.
