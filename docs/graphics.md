# Graphics settings and resolutions

The state of the graphics work as of 2026-12-07: `no_render_mix` and
`modern_display` (both always on, no patches), the rebuilt in-game graphics panel, the
size change in a running game, the strip below the side panel, the
runtime's display modes, and the launcher's paged Patches page. Addresses
and formats are in `docs/game-notes.md` (Graphics start, Graphics
options, Menu pictures); this page says what is built, why, how to test
it and what is open. The checklist is `docs/open.md`, Milestone 9.

Two things matter most to the owner (2026-12-07):

- **The graphics work is always on.** `modern_display` (the panel, the
  sizes, the display modes) and `no_render_mix` are no patches and have no
  switch (owner, 2026-12-07, replacing the one switch "Resolution and
  graphics settings"): switched off, the game broke on a modern screen.
  They are what lets the game run on one.
- **Back is the gem, as in the game.** The launcher's pages have no Back
  button: the lilac gems of the bar at the bottom right lead back (and on
  the Patches page turn its pages), the way the game's own pages do.

## State

| Part | State |
|---|---|
| `no_render_mix` (always on) | Done. Objects on the card whenever the landscape is. On the laptop 5 fps without it, 360 to 384 with it |
| Size from the settings | Done. GfxEngine's mode 3 becomes `display_width` x `display_height` when a map starts |
| Display modes in the runtime | Built, run through SDL's offscreen driver; not yet seen on a real screen |
| The panel's layout | Done. Dialog 0x24 rewritten in a copy of the GUI set, six controls added |
| The panel's logic | Done. Paging, rows, display modes, renderer switch, Apply |
| Size at once in a running game | Done. Apply takes the game's own resolution change; tested headless up and down |
| The strip below the side panel | Done. The small view's box grows to the screen's bottom, the view with it; tested from 1080 to 2160 lines, after size changes in a game, in software |
| The panel's texts | Done in all the game's languages the runtime shows; seen in French, Spanish, Polish, Hungarian, Czech |
| The copy of the GUI set | Freed when the next map's copy took its place |
| Launcher Patches page | Done. Four patches a page, turned with the game's gems; the two graphics switches left it |
| TinyCC build | The panel works there too |
| Windows | The panel and the size change headless (gcc and TinyCC builds); nothing on a real screen yet |

## The owner's decisions

All from 2026-12-07.

- A fresh data folder must not start in the mix of hardware landscape and
  software objects. Both fixes were wanted: the default and "never the
  mix". One switch does both (`no_render_mix`). A faster readback for
  players who want the mix comes later.
- The in-game graphics panel (the computer icon in the side panel) is
  rebuilt, together with modern resolutions. The game's own panel is
  rebuilt; if that turns out bad, our own window drawn over the game
  instead.
- Resolutions: every mode the monitor reports, plus the game's 800x600,
  1024x768 and 1280x1024.
- Display modes: fullscreen, borderless window, window.
- One renderer switch, graphics card or software, with texture quality
  and filtering. The mix is not offered.
- Layout: three resolutions visible as radios with arrows up and down to
  page through the modes, then the display mode, then the renderer.
  Resolution and display mode take effect with an Apply button, the rest
  at once as in the original.
- First a patch, "Resolution and graphics settings" on the Patches page.
  Later the same day: always on, off the Patches page, as is
  `no_render_mix`.
- The launcher's Patches page turns its pages with the gems of the bar at
  the bottom right, as the game's own pages do, instead of a Back button.
- A new size takes effect at once in a running game; if that had not
  worked, at the next map.
- Above 1024 lines the side panel's last box, the one with the small
  view, grows to the screen's bottom: its frame goes on down and the
  small view shows as much more of the map. (The first try, the tab row's
  texture tiled into the strip, looked bad.)
- The panel's new words are translated into every language of the game
  the runtime can show (by Claude; the game's texts have none of them).

## How it works

### The mix

The game registers its settings with defaults in static initializers:
`LandscapeHardware` 1 (0x4e7550), `ObjectHardware` 0 (0x4e75b0). A copy
without `Config/GameSettings.cfg` (the laptop's) therefore starts in the
mix, where GfxEngine locks its 3D surface every frame (0x18c04924) and
the runtime reads it back from the card. `f_004ec270` builds the render
flags in EAX and writes them back into the settings afterwards
(0x4ec753). `patches/s4/objects.c` hooks 0x4ec3ec, right after the
objects bit, and sets it whenever the landscape bit is set, unless
GfxEngine refused hardware objects (0x7b8e70). The game then saves
`ObjectHardware = 1` itself, so the options show it.

### The size

The game knows the resolution only as an index, `Screenmode` (0x7b8d88).
GfxEngine turns it into a size in `f_18c10520` with a table: 0 640x480,
1 800x600, 2 1024x768, 3 1280x1024, 4 1600x1200. The menus always run at
800x600 (index 1); a game runs at `Screenmode`. `patches/s4/display.c`
hooks 0x18c106c7, after the table, and turns mode 3 into the size in
`settings.ini`. Apply writes `Screenmode = 3` through the game's own
settings (0x7b8d88, then `f_004bf870`, which writes
`Config/GameSettings.cfg`). Without a chosen size the game runs mode 3
at 1280x1024, as it shipped.

The game changes the resolution in a running game itself: a click on
one of its resolution radios sends event 0x1f to the map handler, which
asks `CheckRenderConfiguration` and then starts GfxEngine again through
`RebuildRenderEnvironment` (0x18c05cd0). That deletes the engine and
makes it again, with `SetDisplayMode` at the new size, the same way a
map start does (`docs/game-notes.md`, Graphics options). When the chosen
size differs from the current one, Apply sends the click on to the mode
3 radio's event (0x5655b8, mode 3 in ESI), past the radio's test that
mode 3 is new: every size the patch offers is mode 3, so that test
would always stop it.

Until 2026-12-07 this failed for a runtime reason: `EnumDisplayModes`
reported its five modes without a pixel format, the game's mode
callback (0x18c100a0) wants 16 bits, so `CheckRenderConfiguration`
refused every mode without a message. The original panel showed the
other resolutions greyed out during a game for the same reason.

### The display modes

`runtime/video.c`, `show_as_chosen`, called from `video_set_mode` (every
`SetDisplayMode`) and at once from Apply (`video_show_as_chosen`):
`display_mode` 0 is exclusive fullscreen in the closest mode SDL has,
1 borderless over the desktop, 2 a window the size of the mode (scaled
as the window was before). Unset, the window
behaves as before: it keeps the size it opened with.
With a chosen size (`display_width`, `display_height`) that size counts
for every mode, also the menus' 800x600 (owner, 2026-12-07: the menus
scaled into the chosen size): fullscreen keeps its mode and the window its
size from the menu to the map, and the 800x600 frame is scaled in with
bars at the sides. Frames are scaled with `SDL_SCALEMODE_PIXELART` (SDL
3.4; nearest before): whole pixels with blended edges, so a fraction such
as 1.8 doubles no rows. The menu pictures are 800x600, so a larger menu
would not be sharper, only smaller at 1:1.
`video_display_modes` gives the panel its sizes: the game's three and
the monitor's own from 800x600 on, smallest first. Headless, SDL's video
is not running, so only the game's three are there.

### The panel

The panel is dialog 0x24 of the people's GUI set
(`Menu\GUISetRomans.DAT` and the Vikings', Mayas', Trojans', in
`game.lib`). The format and every control are in `docs/game-notes.md`,
Graphics options. `modern_display` has four parts:

- The layout, at 0x4c6333, where the loaded set goes to `f_004c6f10` in
  EDX: a copy of the set in guest memory with the controls of dialog
  0x24 moved and six added (two arrows, the window radio and its label,
  Apply and its label), the dialogs after it shifted. The new ids are
  the first six the set does not use, found at load, so another people's
  set cannot collide. The repurposed radios lose the game's tooltips.
- The labels, `f_00565150` replaced: the game's labels first, then the
  rows ("1920 x 1080") and the texts whose meaning changed, from a table
  by the game's language (0x7b8d48): English, German, French, Spanish,
  Italian, Polish, Swedish, Danish, Norwegian, Hungarian, Czech, Finnish
  and Russian, each in its font's code page (1250 for Polish, Hungarian
  and Czech, 1251 for Russian), English for any other.
- The refresh, `f_00564dd0` replaced: the game's states first, then
  enabling, the rows' selection, the display mode and the renderer.
  0xa30ca0 is set meanwhile, so the clicks the selection causes wait.
- The clicks, hooked at 0x565446 with the control id in EDX: rows,
  arrows and display modes stay in the patch until Apply; the renderer
  radios go on as the game's landscape switch (0x565737 software,
  0x5657ba hardware) and the objects follow (objects.c); texture
  quality and filtering are the game's own. Apply saves the choice and,
  for a new size, goes on as the mode 3 radio (0x5655b8).

What each repurposed control was:

| Control | Original | Now |
|---|---|---|
| 0x48d to 0x48f, labels 0x481 to 0x483 | modes 1 to 3 | three rows of sizes |
| 0x489 | "Landscape Engine" | "Display" |
| 0x494, 0x495, labels 0x48b, 0x48a | landscape software, hardware | fullscreen, borderless |
| 0x486 | "Object Engine" | "Graphics" |
| 0x492, 0x493, labels 0x488, 0x487 | objects software, hardware | software, graphics card |
| new | | arrows (pictures 0x20e, 0x210), window radio, Apply (thumb up 0xaa) |

### The strip below the side panel

The side panel is a column of dialogs that ends at line 1024, and the
landscape starts right of it, so above 1024 lines a strip stayed black.
`display.c` lets the column's last box, the one with the small view
(dialog 2 at 0,768 210x256 in the Romans' set), grow to the screen's
bottom. GuiEngine draws a picture only at its size or smaller
(`docs/game-notes.md`, GUI sets, dialogs and GUI surfaces), so the box
keeps its dialog and picture and the patch puts the lines together:

- A filler dialog continues the box below line 1024, as wide as the
  column, with a plain background and a dialog type (and so a GUI
  surface number) no dialog of the set has, 9 in the Romans' set. It
  opens right after the game opens the box (`OpenDialog` 0x188039f0
  replaced), as high as the screen needs; its callback is 0x41cf20, a
  game function that only returns true.
- When GuiEngine drew the box whole (`f_18803c70` with its type,
  replaced), the patch saves its lines. From the view's last line on, the
  box's surface and then the filler's get the frame's sides: the lines
  from a starting line to the view's end, repeated, the starting line
  chosen where the line above it looks most like the view's last line
  outside the view, so the seam hardly shows (as ReSettlered II widens
  its frame). The frame's bottom (16 lines) goes to the screen's bottom.
- The small view (`EnableCameraWindow` 0x18c07d10, replaced) gets the
  same number of lines more, with GfxEngine's limit of 256 lines raised
  for that call. After a size change the box is drawn whole again and
  the patch asks for the view again with the game's values.
- Apply sets the filler's height for the new size before GfxEngine is
  made again; GuiEngine then makes the surfaces again from the dialogs.
  Writing into a surface never goes past the lines GfxEngine's rectangle
  for it has (0x18c40a68), which can still be the fixed size for a moment.
- In a game GfxEngine has the filler's surface already at a fixed size
  (210x256 for number 9) and `CreateGuiSurface` only moves it. For the
  filler's number in the patch's set, `CreateGuiSurface` (replaced) frees
  that surface and makes it at the filler's size, with GfxEngine's "GUI
  only" byte set meanwhile the way `f_18c08a40` does it.

GuiEngine keeps a pointer to the set and copies nothing, so the patch
frees its copy of the last map once GuiEngine has the next one (at the
next `OpenDialog`). `guest_free` in `runtime/mem.c` is new for it.

### Settings

| Where | Key | Meaning |
|---|---|---|
| `settings.ini` | `display_width`, `display_height` | the size for mode 3; unset, mode 3 stays 1280x1024 |
| `settings.ini` | `display_mode` | 0 fullscreen, 1 borderless, 2 window; unset, the window as before |
| `Config/GameSettings.cfg` | `Screenmode` | 3 after Apply |

### The launcher's Patches page

`page_patches` in `runtime/launcher.c` shows four patches a page. The
gems are pictures 65 and 67 of `Gfx/0.gfx` (66 and 68 pressed), 43 by
65, at 512,516 and 679,516, measured on the game's map settings screen.
The left gem goes back a page, or to the main page from the first; the
right one only shows where another page follows; the oval holds "1 / 2".
Without the game's pictures there are Back and Next buttons.

## Testing

- Open the panel headless at 800x600: the free game chain with
  `--set skip_intro=1`, then the options icon and the computer:
  `--click 10000:630,254 --click 15000:550,420 --click 21000:700,548
  --click 28000:700,548 --click 35000:700,548 --click 48000:22,20
  --click 51000:25,228`. The panel's dialog sits at 0,250, so a control
  at x,y in the dialog is clicked at x + 8, 250 + y + 8 (radios are 17
  by 17). The TinyCC build compiles first and needs later clicks; this
  chain worked: `--click 15000:630,254 --click 20000:550,420 --click
  26000:700,548 --click 33000:700,548 --click 40000:700,548 --click
  60000:22,20 --click 63000:25,228`.
- Apply leaves `display_*` in `settings.ini` of the user folder and
  `Screenmode = 3` in its `Config/GameSettings.cfg`. A size from
  `--set display_width=... --set display_height=...` with
  `Screenmode = 3` in a prepared `GameSettings.cfg` shows in a game.
- A fresh user folder starts a map at 1280x1024 (`Screenmode` 3), so a
  size change at once needs another row: after the chain, `--click
  54000:38,304 --click 56000:45,572` chooses 1024x768 and applies it;
  `--exit-after 64000 --screenshot` must then write 1024x768, and `-v`
  shows `SetDisplayMode(1024, 768, 16)` after the click. The TinyCC
  chain takes `--click 66000:38,304 --click 68000:45,572`.
- Tested headless on 2026-12-07 (Windows, gcc build): 1280x1024 to
  1024x768; to 800x600 and back to 1280x1024; Software, then 1024x768;
  with a throwaway 1920x1080 in `video_display_modes`, 1280x1024 to
  1920x1080; the patch off, the game's own radio to 1024x768 (it saves
  `Screenmode = 2`). The TinyCC build 1280x1024 to 1024x768, without and
  with the hot module. Each time the panel, the side panel and the map were drawn
  at the new size.
- The strip: `--set display_width=1920 --set display_height=1080` (or
  2560x1440, 3840x2160) after the free game chain and `--exit-after
  50000 --screenshot`; look at the bottom left. Tested headless on
  2026-12-07: 1080, 1440 and 2160 lines, 1440 in software, a change from
  1280x1024 to 1920x1080 (with the throwaway mode) and from 1920x1080 to
  1024x768 in a game, the TinyCC build at 1440, and two maps in one run
  (end the game: `--click 48000:22,60 --click 51000:180,228 --click
  54000:55,437`, the statistics' gem `--click 60000:612,548`, then the
  free game chain again from 64000); the first map's copy of the set was
  freed at the second (tested with the tiled filler before).
- Texts in another language: `--set game_language=N` (2 French, 3
  Spanish, 5 Polish, 11 Hungarian, 13 Czech were looked at).
- Paging needs more than three sizes; headless has only three. For the
  test a throwaway line in `video_display_modes` added four invented
  modes.
- Another people's set: a throwaway hook at 0x4c6292 that sets EAX
  (1 Vikings, 2 Mayas, 4 Trojans, anything else Romans) loads that set
  in a Roman game. The Viking and Maya backgrounds come out garbled then,
  the original panel's too, since that game has not loaded their
  pictures; the controls are right.
- The GUI set itself can be dumped the same way, from a throwaway hook at
  0x4c6333 writing `EDX` and the size from 0x4c630b. Never commit a dump.
- The patches of the TinyCC build reach the runtime only through
  `exports[]` in `runtime/module_tcc.c`; a function missing there stops
  the start with "unresolved reference".
- The menu pictures of `0.gfx` can be looked at with a small program
  linked with `runtime/s4pics.c` (`pictures_open`, `picture_load`) and a
  stand-in for `find_file`. The in-game GUI's pictures are not in
  `0.gfx` (probably set 22, whose index files differ); candidates were
  tried by putting them into the panel and taking a screenshot.

## Pitfalls

- A replaced function (`MOD_REPLACE`) that calls the guest after
  `MOD_ORIGINAL` must give back `cpu.last_ret`: the caller checks its
  return address there, and a guest call leaves `RT_RETURN` in it. The
  first version stopped with "return to untranslated address" when the
  options opened. `display.c` keeps it with EAX, ECX and EDX (`keep`,
  `restore`).
- A hook in the middle of a function must leave EAX, ECX and EDX as it
  found them when it calls the guest.
- `IGuiEngine` methods are stdcall with `this` first; the imports are in
  `patches/s4/gog/addr.h`.
- The in-game GUI has no wooden text button; its buttons are icons with
  tooltips, so Apply is the thumb up of the yes and no questions with a
  label beside it.
- `CheckRenderConfiguration` and GfxEngine's setup log most failures
  through `f_18c0fc80`, an empty function: a refusal leaves no line in
  the log. Throwaway hooks on its steps (`docs/game-notes.md`, Graphics
  options) found the missing pixel format.
- GuiEngine draws a dialog at the size in the set whatever size its GUI
  surface has. The first filler of 416 lines went into the fixed 210x256
  surface and overwrote the surface object behind it; the stop came later
  as a call to address 0 from 0x18c0496e.
- `BeginWriteToSurface` gives the pitch in bytes, not pixels.

## Open

- The three display modes on a real screen (fullscreen, borderless,
  window), on Linux and Windows. Not tried here: a test window would
  have opened on the owner's only screen.
- The size at once on a real screen, in each display mode, and with a
  saved game loaded afterwards.
- The grown box on a real screen; the magnifiers' zoom and the
  crosshair with a taller view not tried.
- The game's own words for low and high texture quality are too wide
  for the one line the layout gives them in Polish ("Wysoka") and
  Hungarian ("Alacsony").
- The translations by a native speaker; Finnish and Russian not seen
  (the GOG copy has neither).
- A look at the panel and the grown box with each people played
  (Vikings, Mayas, Trojans): their box picture, view and free dialog type.
- The game itself never frees its own buffer of the GUI set (0x7b875c),
  as in the original.
- A faster readback for the mix (later, owner).
- The launcher's Patches page without the game's pictures (Back and
  Next buttons) was not looked at.
- Windows on a real screen: so far only headless runs there.
