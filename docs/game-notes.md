# Game notes: Die Siedler IV Gold (GOG)

Everything known about the game's files, executables and data. Every
address here was read from the binary; nothing is guessed. Addresses are
the GOG version's (`S4_Main.exe` 2.50.1516) unless a line says otherwise.

## The copy we have

GOG "The Settlers 4 Gold", English, installed with GOG Galaxy.

| Field | Value |
|---|---|
| GOG game id | 1207659254 |
| GOG build id | 52396510188605666 |
| Main program | `Exe/S4_Main.exe`, working directory `Exe/` (from `goggame-1207659254.info`) |
| Editor | `Editor/S4Editor.exe`, working directory `Editor/` |
| Language | English (registry `Language` = 0) |

The GOG installer writes these values under `HKLM\Software\BlueByte\Settlers4`
(`goggame-1207659254.script`); the game reads them through `ADVAPI32`
(`RegOpenKeyExA`, `RegQueryValueExA`, string `SOFTWARE\BlueByte\Settlers4\`):

| Key | Value | Data |
|---|---|---|
| `Settlers4` | `Language` | dword 0 |
| `Settlers4` | `Version` | dword 1516 |
| `Settlers4` | `Program` | `exe\s4_main.exe` |
| `Settlers4` | `Path` | install folder |
| `Settlers4\Extra1` | `CDVersion` | dword 901 (Mission CD) |
| `Settlers4\Extra2` | `CDVersion` | dword 1090 (Trojans add-on) |
| `Settlers4\S4Editor` | `Language`, `Version` (1644), `EditorPath`, `Help`, `DataPath`, `UserMapDir`, `SourceMapDir` | |

The runtime has to answer these registry reads itself. The install also
registers a compatibility shim database (`goggame.sdb`) and enables the
Windows DirectPlay feature (`directplay.cmd`); neither matters to us.

## Executables and DLLs

All are 32-bit x86 PE files (machine 0x14c). Our own Blue Byte modules
were built with Visual C++ 6.0 (linker 6.0), Release, from
`D:\Src\SourceSafe\Settlers4Project\...` (PDB paths in the debug
directories; the PDBs are not shipped). None is packed: section names are
the standard ones and `.text` entropy is 6.1 to 6.6. No SafeDisc or other
copy protection signature was found (`stxt`, `SECDRV`, `SafeDisc` absent).

`S4_Main.exe` still contains the strings `Please insert a Settlers IV
CD-ROM in any CD drive.` and imports `GetDriveTypeA`; whether the GOG
build still runs a CD check, and how it passes, is not known yet. Find
out from the code before answering it in the runtime.

### Game modules (Blue Byte, in scope for translation)

sha256 per file, timestamp from the PE header (UTC).

| File | Size | Base | Entry | Built | sha256 |
|---|---|---|---|---|---|
| `Exe/S4_Main.exe` | 2633811 | 0x00400000 | 0x005b063a | 2003-10-14 | `4b1670e105a2e75da73f6248d8ac88264543c5480b3fa19066a3d61d95ce29b1` |
| `Exe/GfxEngine.dll` | 299091 | 0x18c00000 | 0x18c3003a | 2001-11-20 | `4a78e4659e9c1f216be4ad0b5afab5263d0036b7cbb5a5bf92409283092591ab` |
| `Exe/GuiEngine2.dll` | 53333 | 0x18800000 | 0x1880877d | 2001-11-20 | `cf2c8da1b52546fe0abc1757c356f5945976ee42e58d3d03a480d09be7e41ae0` |
| `Exe/EventEngine.dll` | 24664 | 0x18400000 | 0x18402185 | 2001-11-20 | `1f61e593f371eec9ac789c60113a63d392bfdd103cb183ae8b0f71a7cccdd9fb` |
| `Exe/SoundEngine.dll` | 36949 | 0x19000000 | 0x190049b5 | 2001-12-11 | `2eb00e4b0f0dd3ca27873ebd1be6aee2616037dab32e6c901ce12aec4e5ab389` |
| `Exe/VideoEngine.dll` | 20568 | 0x19400000 | 0x1940133a | 2001-11-20 | `3593786936c2377a34b409647ef3155d529f41c7367ead16317f4e670f6a16fc` |
| `Exe/EconomyAI.dll` | 106580 | 0x19800000 | 0x19814ad8 | 2001-11-20 | `4ac3c8b3f791c70647c8baddb2c8b4494d41bdc81e71020609682390400efdbd` |
| `Exe/MapAccess.dll` | 45139 | 0x19c00000 | 0x19c0649f | 2001-11-20 | `4915cf1fc90e33173520c725dedcd472fde77af63a10f91868d8b7c3eda4e29f` |
| `Exe/MapGenerator.dll` | 45139 | 0x1a800000 | 0x1a807e07 | 2001-11-20 | `f843d491c14fabba9eff93a59901a6b626e640284deacdd5ca067ebf7625e8c8` |
| `Exe/SaveGameAccess.dll` | 41053 | 0x1ac00000 | 0x1ac04e39 | 2001-11-20 | `f9a60665e54070e26643afb0056bc587d055dbb17bd0a4fc95fe70a0e1ca5fed` |
| `Exe/S4_BBGCClient.dll` | 57422 | 0x1a400000 | 0x1a407f7b | 2001-05-30 | `a7f90256f0a43eb5f9a16cf154e7dc2b3fefe8788b5a4f8feddd987243af7e8c` |
| `Exe/BB_Support.dll` | 36951 | 0x18000000 | 0x18003efb | 2002-01-22 | `2c178acc130934b073098c8cec96d58240da56575e45bc3f188cbd16da2a6fde` |
| `Exe/RTComp.dll` | 122958 | 0x10000000 | 0x10017ca5 | 2001-02-15 | `1d6fe69fcb9a7cf562c09778b81d097c038e9f625235b87dfd35c2fd05aa022a` |
| `Exe/Utility.dll` | 102400 | 0x10000000 | 0x10014b41 | 2001-01-23 | `5a5878b2fdc79d65500ed31c6404d88521a1aaf4055befb0c3e7aa61a77a9508` |

`S4_Main.exe` has no relocations (fixed at 0x400000). Every DLL has a
`.reloc` section. Most DLLs have distinct preferred bases, but `RTComp.dll`
and `Utility.dll` (and the editor's `LngSat*.dll`) all want 0x10000000,
so at least one of them must be relocated, just as Windows does.

`S4_Main.exe` imports `GfxEngine`, `GuiEngine2`, `EventEngine`,
`SoundEngine`, `VideoEngine`, `EconomyAI`, `MapAccess`, `MapGenerator`,
`S4_BBGCClient` and `BB_Support` statically. `RTComp.dll` (exports
`GetLibInstance`, `GetLibVersion`) and `Utility.DLL` (BMP and JPEG
load/save) appear only as strings and are loaded with `LoadLibraryA`. The
strings `WS2_32.DLL` and `WSOCK32.DLL` suggest the network code loads
Winsock dynamically too.

### Third-party middleware (shipped as binaries)

| File | Product | Version | Base | sha256 |
|---|---|---|---|---|
| `Exe/mss32.dll` | Miles Sound System | 6.1c | 0x21100000 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` |
| `Exe/mp3dec.asi` | Miles MP3 decoder provider | 6.1c | 0x26f00000 | `0a6db88a5fad28168c1dac700473c5709b17802c33e36b2668c3300c1e580fad` |
| `Exe/mssv12.asi` | Miles voice codec provider | 6.1c | 0x26600000 | `1f27fed68d5985d7cb923508a9764c32a2ea6747069588afb166197e8bbfb508` |
| `Exe/mssv29.asi` | Miles voice codec provider | 6.1c | 0x26400000 | `ccaa347d91388314d2d480c019f1746d2718319b55642c4b43b434dca5c57153` |
| `Exe/binkw32.dll` | Bink video | 1.2d | 0x30000000 | `b80c9c91cf3d354d38a89d136793a141c9cbd19e2a6118c8a3863af674e7cd8f` |

`mss32.dll` creates its own threads and drives `waveOut`, `midiOut` and
DirectSound; the `.asi` files are Miles RIB providers loaded by
`mss32.dll` at run time. `binkw32.dll` has 30 code sections named for its
blitters (`BINK32`, `BINKYUY2`, ...) and plays sound through Miles
(`BinkOpenMiles`).

### Microsoft runtime DLLs (shipped next to the game)

| File | Version | sha256 |
|---|---|---|
| `Exe/MSVCRT.DLL` | 6.00.8797.0 | `887eb5ce93edb7192ca3e9220f07f9ca0f94db02af5862ebcbdfcb852db99fd1` |
| `Exe/MSVCP60.DLL` | 6.00.8168.0 | `2b6b93c2d66969eb00258e2b5ad6172decebada096e3b1b077a3380c80e4a072` |
| `Exe/MSVCIRT.DLL` | 6.00.8168.0 | `647f7534aaaedffa93534e4cb9b24bfcf91524828ff0364d88973be58139e255` |
| `Exe/DbgHelp.dll` | 5.00.2195.2104 | `cd3f9b8385b4b0e094eae21ef1c899a741af855f4b7239d4caa9b9c213ae6015` |

On real Windows `MSVCRT.DLL` is a KnownDLL, so the system copy is used
instead of this one. `DbgHelp.dll` is loaded by `BB_Support` only for
crash dumps (`BBSupportLoadDbgHelpDll`).

### Not ours

| File | What it is |
|---|---|
| `Exe/ddraw.dll` (2018, MSVC 14, sha256 `0acac8ca...0131`) | A DirectDraw/Direct3D 1-7 wrapper added by GOG (RTTI names `m_IDirect3D7`, `m_IDirectDrawSurface7`, the dxwrapper project's naming). It replaces the system `ddraw.dll`. We implement DirectDraw ourselves and ignore it. |
| `Editor/ddraw.dll`, `Editor/dxwrapper.dll`, `Editor/dxwrapper.ini` | DxWrapper stub and DLL by Sadrate (1.0.188.1 / 1.0.3897.21) for the editor. |
| `S4.exe` (2000-10-24, 40960 bytes) | Old autorun/launcher: `CreateProcessA`, a window with a bitmap. Not needed. |
| `bbinst.dll` | Blue Byte InstallShield extension. Not needed. |
| `unins000.*`, `goggame*`, `webcache.zip`, `*.ico` | GOG installer and Galaxy files. |

### Editor (later, optional)

`Editor/S4Editor.exe` (2.0.1644, sha256 `cd482971...4c74783`, base
0x400000, no relocations) with its own copies of `GfxEngine.dll`
(identical to the game's), `MapGenerator.dll` (identical), `BB_Support.dll`
(older build) and the language resource DLLs `LngSat00.dll` and
`LngSat01.dll`. It uses common controls, property sheets and file
dialogs, so it needs a much larger slice of `USER32` than the game.

## S4_Main.exe in detail

Version resource: FileVersion `2, 50, 1516, 0`, ProductName `The Settlers
IV`, company Blue Byte Software. Rich header: VC++ 6.0 SP5-era tools
(build 8966 objects, 8447 linker). An 83-byte overlay after the last
section is the CodeView `NB10` record.

| Section | VA | Virtual size | Raw size | Notes |
|---|---|---|---|---|
| `.text` | 0x00401000 | 0x1bf737 | 0x1c0000 | 1.75 MiB of code |
| `.rdata` | 0x005c1000 | 0x063560 | 0x064000 | IAT at 0x5c1000, vtables, RTTI, strings |
| `.data` | 0x00625000 | 0x40f564 | 0x05d000 | 64 MiB virtual: about 63 MiB is zero-filled BSS |
| `.rsrc` | 0x00a35000 | 0x000e20 | 0x001000 | version, icon, a dialog |

The image spans 0x400000 to 0xa36000.

### Start-up

The entry point 0x5b063a is the standard VC6 `WinMainCRTStartup`: it
installs an SEH frame through `fs:[0]`, calls `__set_app_type`,
`__getmainargs`, the `_initterm` lists (C initialisers 0x626504..0x626508,
C++ constructors 0x625000..0x626500), skips the program name in
`_acmdln`, calls `GetStartupInfoA` and `GetModuleHandleA(NULL)`, and then
`WinMain` at **0x582800**. Its return value goes to `exit`.

So the runtime must provide a thread information block reachable through
`fs` from the very first instruction, and MSVCRT's start-up exports.

Before that, the DLLs initialise in import order: `MSVCRT.DLL`'s
`_CRTDLL_INIT` (0x78003428) creates its heap, a TLS slot, the standard
handles and the code page tables, reads the command line and the
environment, asks `GetProcAddress(kernel32, "IsProcessorFeaturePresent")`
and installs its unhandled exception filter; `MSVCP60.DLL`'s entry
(0x780c1000) needs MSVCRT ready and calls `DisableThreadLibraryCalls`.
The first C++ constructor of `S4_Main.exe` (0x401000) builds the
`std::ios_base::Init` object of `MSVCP60`.

What `WinMain` (0x582800) does first, as far as the runtime has run it:

1. `OpenMutexA` and then `CreateMutexA` (calls returning to 0x58283b and
   0x58286c): the single-instance check.
2. `timeGetTime`, `GetModuleFileNameA`, then the file version of its own
   executable (`GetFileVersionInfoSizeA`, `GetFileVersionInfoA`,
   `VerQueryValueA` of `"\"`; the calls are at 0x583723, 0x583744 and
   0x583761).
3. `GetFileAttributesA("Gfx")` relative to the current directory
   (0x5836f6). Started from `Exe\`, the folder is missing, so the game
   changes to the parent with `SetCurrentDirectoryA` (0x582977) and checks
   `Gfx`, `Config` and `Save` again.
4. Through `MSVCRT`'s `fopen` it opens `Version.txt` in the install folder
   (the call returning to 0x588f9c). GOG's copy has no such file, so the
   open fails and the game constructs a `CBBFileException`
   (`BB_Support.dll`, the call returning to 0x588fb3) to throw. Whether a
   handler catches it is not known yet.

Code between 0x4e3537 and 0x4e393e uses `cpuid` and `rdtsc`, probably a
CPU check (not run yet).

### Imports

| DLL | Count | What for |
|---|---|---|
| `KERNEL32` | 50 | files (`CreateFileA`, `ReadFile`, `FindFirstFileA`, `MapViewOfFile`), `LoadLibraryA`/`GetProcAddress`, timers (`QueryPerformanceCounter`, `GetTickCount`), `CreateMutexA`/`OpenMutexA` (single instance), `CreateProcessA`, `Sleep`, thread priority |
| `USER32` | 38 | one window (`RegisterClassExA`, `CreateWindowExA`), dialogs (`DialogBoxParamA`), cursor and capture, clipboard, `MessageBoxA` |
| `GDI32` | 8 | `BitBlt`, compatible DCs and bitmaps, `GetDIBits` |
| `ADVAPI32` | 5 | registry, `GetUserNameA` |
| `WINMM` | 3 | `timeBeginPeriod`, `timeEndPeriod`, `timeGetTime` |
| `SHELL32` | 1 | `ShellExecuteA` |
| `OLEAUT32` | 2 | `SysStringLen`, `SysFreeString` |
| `VERSION` | 3 | reads version resources |
| `MSVCRT` | 114 | C runtime, C++ EH (`__CxxFrameHandler`, `_CxxThrowException`), RTTI (`__RTDynamicCast`), `_setjmp3`/`longjmp` |
| `MSVCP60` | 142 | `std::basic_string`, iostreams, `strstreambuf`, locale |
| game DLLs | 211 | see above; `GfxEngine` alone 79 |

`S4_Main.exe` imports neither `CreateThread` nor DirectX. Rendering goes
through `GfxEngine.dll`, sound through `SoundEngine.dll`, video through
`VideoEngine.dll`. The window messages are pumped by `EventEngine.dll`
(`PeekMessageA`, `GetMessageA`, `DispatchMessageA`, `DefWindowProcA`).

### C++

383 RTTI type descriptors (`.?AV...@@`) in `S4_Main.exe`, for example
`CWorldManager`, `CMapFile@S4`, `CPersistence`, `CSettlerMgr`-related
classes, `CTree`, `CAnimal`, `CPile`. Class names come for free with
every vtable that has a complete object locator, which helps naming
functions. C++ exceptions are used (`CBBException`, `CBBFileException`,
`CS4InvalidMapException`, `CPersistence::SerialError`), thrown through
MSVCRT's `_CxxThrowException` and unwound by SEH. The translation has to
support SEH frames on `fs:[0]` and `RaiseException`-style unwinding.

Source file names left in assertion strings show the code layout:
`S4_MAIN\Main\States\StateMainMenu.cpp`, `StateGameII.cpp`,
`MapObjects\Settler\SettlerMgr.cpp`, `Pathing\TilesAndLinks.cpp`,
`Net\GameHost.cpp`, `Script\Script.cpp`, `LoadSave\CSaveFile.cpp`,
`BaseLib\Source\ConfigManager\ConfigFile.cpp`, `BaseLib\Source\Xml\reader.cpp`.

## Graphics path

`GfxEngine.dll` imports only `DirectDrawCreate` from `DDRAW.dll`; Direct3D
is reached through `QueryInterface` (export `QueryD3DInterface`, message
`The Settlers IV needs at least DirectX7.0`). It has a hardware renderer
(textured landscape and objects, needs 4444 textures and alpha blending)
and a software renderer that writes 16-bit pixels into DirectDraw surfaces
(`Set_555_GfxMode`, `Set_565_GfxMode` in `VideoEngine`,
`ConvertRgbToHicol` in `GfxEngine`).

The settings choose between them: `Config/GameSettings.cfg` has
`LandscapeHardware` and `ObjectHardware`, `Config/Video.cfg` has
`[ADVGAMESETTINGS] PureSoftwareMode`, `ForceBlit`, `ShowVideos`. With
`PureSoftwareMode = 1` the game should need only DirectDraw surfaces and
blits, which makes it the natural first target.

`GuiEngine2.dll` draws text with GDI (`CreateFontA`, `DrawTextA`,
`GetTextExtentPoint32A`) into GDI DCs taken from DirectDraw surfaces
(`GetGuiSurfaceDC`/`ReleaseGuiSurfaceDC` in `GfxEngine`). So GDI text
rendering into a surface is needed early, for the menus.

## Sound and video path

`SoundEngine.dll` uses 47 `AIL_*` functions of `mss32.dll`, the `WINMM`
mixer API (volume) and one `DSOUND.dll` import by ordinal (#2). Music is
MP3 (`Snd/*.mp3`, decoded by `mp3dec.asi`); effects are in `Snd/0.snd`.
`VideoEngine.dll` uses 9 Bink functions and renders frames into a 16-bit
buffer (`RenderToSurface`). Videos: `Video\BB_Logo.bik`, `Intro.bik`,
`S4.bik`, `Cut1..3.bik`, `Extro.bik` and others.

## Threads

The game modules themselves start no threads; `S4_BBGCClient.dll` (the
long-gone Blue Byte Game Channel client, Winsock) does. `mss32.dll` and
`binkw32.dll` create threads and use mutexes and events. Single-player
therefore needs threads only inside the middleware.

## Data files

Sizes are for this copy. None of these formats is decoded yet; magic
values are the first bytes of the file.

| Path | Files | Size | First bytes | What |
|---|---|---|---|---|
| `gfx.lib` | 1 | 22.8 MB | `00 88 6e 76 ...` | graphics archive (format unknown) |
| `game.lib` | 1 | 1.5 MB | | game data archive (format unknown) |
| `Gfx/*.gfx` | 31 | 268 MB | `03 80 00 00` | sprite sets |
| `Gfx/*.gil`, `*.dil`, `*.jil`, `*.pil`, `*.sil`, `*.pi2`, `*.pi4` | | small | `03 80 00 00` | index files into the `.gfx` sets |
| `Gfx/*.p24..p26`, `*.p44..p46`, `*.pa5`, `*.pa6` | | | `01 80` / `03 80` | palettes or palette variants (5 and 6 bit suffixes match 555 and 565) |
| `Gfx/2.gh5`, `2.gh6`, `2.gl5`, `2.gl6` | 4 | | `00 80 00 00` | landscape textures, high and low detail, 555 and 565 |
| `Snd/0.snd` + `Snd/0.sil` | 2 | 10.9 MB | `02 80 00 00` | sound effects and their index |
| `Snd/*.mp3`, `Snd/Campaign/` | 81 | 137 MB | MPEG audio | music |
| `Video/*.bik` | 11 | 123 MB | `BIKi` | Bink videos |
| `Map/**/*.map` | 257 | 149 MB | | maps (Campaign, Multiplayer, Singleplayer, Tutorial, User) |
| `Map/**/*.edm` | 1 | | | editor map |
| `Config/*.cfg` | 3 | | text | `GameSettings.cfg`, `MiscData1.cfg`, `Video.cfg`; text with `[SECTION] { key = value }` blocks |
| `Save/` | | | | save games (empty in this copy) |
| `Logo/Current/*.png` | 18 | | PNG | player logo images |

The file name suffix pattern `...5` / `...6` (555 and 565) recurs for
graphics, which matches the game choosing its data by the pixel format of
the DirectDraw surface.

## Open questions

- Does the GOG `S4_Main.exe` still check for a CD, and where?
- Which DirectDraw interfaces and surface formats does the software path
  actually use (DirectDraw 1, or `IDirectDraw7` through `QueryInterface`)?
- Which `DSOUND` function is ordinal 2 for this import, and does Miles or
  `SoundEngine` call it?
- Formats of `gfx.lib`, `game.lib`, `.gfx`/index files, `.snd`, `.map`.
- Is the `CBBFileException` for the missing `Version.txt` caught, and
  what does the game do without the file?
