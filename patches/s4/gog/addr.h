/* Game addresses the patches use, for the GOG version (S4_Main.exe
 * 2.50.1516 and its GfxEngine.dll). Each is documented in
 * docs/game-notes.md. Function addresses are 8 hex digits without 0x, for
 * MOD_REPLACE and MOD_ORIGINAL. */
#ifndef S4R_ADDR_H
#define S4R_ADDR_H

/* GfxEngine's IGfxEngine::InitEngine and RebuildRenderEnvironment
 * (stdcall members): both take the render configuration by value right
 * after this, so its flags dword (bit 0 LandscapeHardware, bit 1
 * ObjectHardware) is the second stack argument */
#define FN_GFX_INIT_ENGINE 18c05220
#define FN_GFX_REBUILD_RENDER 18c05cd0

/* the right-button drag in the map's input handler: the test whether
 * dragging may scroll (BorderScroll off, or not fullscreen) and the place
 * where dragging goes on when it may; a hook in
 * config/s4_main-gog-2.50.1516.json */
#define HOOK_DRAG_SCROLL_TEST 004c8287
#define DRAG_SCROLL_ALLOWED 0x4c829bu

#endif
