# Graphics settings and resolutions

The state of the graphics work as of 2026-12-07: the patches
`no_render_mix` and `modern_display` ("Resolution and graphics settings"
on the launcher's Patches page), the rebuilt in-game graphics panel, the
runtime's display modes, and the launcher's paged Patches page. Addresses
and formats are in `docs/game-notes.md` (Graphics start, Graphics
options, Menu pictures); this page says what is built, why, how to test
it and what is open. The checklist is `docs/open.md`, Milestone 9.

Two things matter most to the owner (2026-12-07):

- **The whole graphics work is one patch.** "Resolution and graphics
  settings" (`modern_display`) on the Patches page switches all of it
  off at once: the game's own panel, its own sizes, the window as before.
  Off is the original. Anything added later to the panel belongs in this
  patch, so the switch keeps covering it.
- **Back is the gem, as in the game.** The launcher's pages have no Back
  button: the lilac gems of the bar at the bottom right lead back (and on
  the Patches page turn its pages), the way the game's own pages do.

## State

| Part | State |
|---|---|
| `no_render_mix` (on) | Done. Objects on the card whenever the landscape is. On the laptop 5 fps without it, 360 to 384 with it |
| Size from the settings | Done. GfxEngine's mode 3 becomes `display_width` x `display_height` when a map starts |
| Display modes in the runtime | Built, run through SDL's offscreen driver; not yet seen on a real screen |
| The panel's layout | Done. Dialog 0x24 rewritten in a copy of the GUI set, six controls added |
| The panel's logic | Done. Paging, rows, display modes, renderer switch, Apply |
| Size at once in a running game | Not possible yet; takes effect at the next map start |
| Launcher Patches page | Done. Four patches a page, turned with the game's gems |
| TinyCC build | The panel works there too |
| Windows | Not tested |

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
- The patch is "Resolution and graphics settings" on the Patches page;
  switched off, everything is as the original.
- The launcher's Patches page turns its pages with the gems of the bar at
  the bottom right, as the game's own pages do, instead of a Back button.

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
`Config/GameSettings.cfg`). With the patch off the game runs mode 3 at
1280x1024, as it shipped.

GfxEngine changes its display mode only in `InitEngine` (0x18c05220),
which runs when a map starts. In a running game the game calls
`RebuildRenderEnvironment` (0x18c05cd0): it logs the new size ("Set
window setup") but makes no new surfaces and calls no `SetDisplayMode`.
Sending `f_004ec270` the first argument 0 (its `InitEngine` way) from
0x4eccea changed nothing either. That is why the original greys the
resolutions out during a game, and why the panel says "From the next
map" after Apply when the size changed.

### The display modes

`runtime/video.c`, `show_as_chosen`, called from `video_set_mode` (every
`SetDisplayMode`) and at once from Apply (`video_show_as_chosen`):
`display_mode` 0 is exclusive fullscreen in the closest mode SDL has,
1 borderless over the desktop, 2 a window the size of the mode (scaled
as the window was before). Unset, or with the patch off, the window
behaves as before: it keeps the size it opened with.
`video_display_modes` gives the panel its sizes: the game's three and
the monitor's own from 800x600 on, smallest first. Headless, SDL's video
is not running, so only the game's three are there.

### The panel

The panel is dialog 0x24 of the people's GUI set
(`Menu\GUISetRomans.DAT` and the Vikings', Mayas', Trojans', in
`game.lib`). The format and every control are in `docs/game-notes.md`,
Graphics options. The patch has four parts:

- The layout, at 0x4c6333, where the loaded set goes to `f_004c6f10` in
  EDX: a copy of the set in guest memory with the controls of dialog
  0x24 moved and six added (two arrows, the window radio and its label,
  Apply and its label), the dialogs after it shifted. The new ids are
  the first six the set does not use, found at load, so another people's
  set cannot collide. The repurposed radios lose the game's tooltips.
- The labels, `f_00565150` replaced: the game's labels first, then the
  rows ("1920 x 1080") and the texts whose meaning changed, German when
  the game's language (0x7b8d48) is 1, English otherwise.
- The refresh, `f_00564dd0` replaced: the game's states first, then
  enabling, the rows' selection, the display mode and the renderer.
  0xa30ca0 is set meanwhile, so the clicks the selection causes wait.
- The clicks, hooked at 0x565446 with the control id in EDX: rows,
  arrows and display modes stay in the patch until Apply; the renderer
  radios go on as the game's landscape switch (0x565737 software,
  0x5657ba hardware) and the objects follow (objects.c); texture
  quality and filtering are the game's own.

What each repurposed control was:

| Control | Original | Now |
|---|---|---|
| 0x48d to 0x48f, labels 0x481 to 0x483 | modes 1 to 3 | three rows of sizes |
| 0x489 | "Landscape Engine" | "Display" |
| 0x494, 0x495, labels 0x48b, 0x48a | landscape software, hardware | fullscreen, borderless |
| 0x486 | "Object Engine" | "Graphics" |
| 0x492, 0x493, labels 0x488, 0x487 | objects software, hardware | software, graphics card |
| new | | arrows (pictures 0x20e, 0x210), window radio, Apply (thumb up 0xaa) |

### Settings

| Where | Key | Meaning |
|---|---|---|
| `settings.ini` | `no_render_mix`, `modern_display` | the patches, 1 on |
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

## Open

- The three display modes on a real screen (fullscreen, borderless,
  window), on Linux and Windows. Not tried here: a test window would
  have opened on the owner's only screen.
- The size at once in a running game: GfxEngine's surfaces and display
  mode would have to be made again. Open, the owner decides whether it
  is worth it.
- Whether GuiEngine keeps the copy of the GUI set or copies it: until
  known, every map start leaves one copy (about 60 KB) behind.
- The black strip below the side panel above 1024 lines: the side
  panel's dialogs end at y 1024 (dialog 2 at 768 with height 256).
- Texts in the game's other languages; German and English now, English
  for the others. The game's own texts are used for "Resolution",
  "Software", "Low", "High", "Texture Quality", "Filtering".
- A look at the panel with each people played (Vikings, Mayas,
  Trojans).
- A faster readback for the mix (later, owner).
- The launcher's Patches page without the game's pictures (Back and
  Next buttons) was not looked at.
- Windows: none of this was run there.
