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
/* the map input handler's this (EBX) during the drag: the press point in
 * client pixels */
#define DRAG_PRESS_X 0x98u
#define DRAG_PRESS_Y 0x9cu
/* scrolling starts (scroll mode flag set, FixCursor and the jump to the
 * middle follow); each move while scrolling (ECX, ESI: pointer in client
 * pixels), where the distance goes to EDI and [EBP+8] and the camera is
 * moved from DRAG_MOVE_CAMERA on; the pointer put back to the middle; the
 * pointer put back to the press point on release. DRAG_DONE is the
 * handler's common exit. */
#define HOOK_DRAG_START 004c82dc
#define HOOK_DRAG_MOVE 004c8378
#define DRAG_MOVE_CAMERA 0x4c83b2u
#define HOOK_DRAG_RECENTER 004c83cc
#define HOOK_DRAG_RELEASE 004c8762
#define DRAG_DONE 0x4ca47du

#endif
