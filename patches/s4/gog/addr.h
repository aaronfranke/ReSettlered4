/* Game addresses the patches use, GOG version (S4_Main.exe 2.50.1516 and its GfxEngine.dll),
 * each in docs/game-notes.md; functions as 8 hex digits for MOD_REPLACE. */
#ifndef S4R_ADDR_H
#define S4R_ADDR_H

/* GfxEngine's IGfxEngine::InitEngine and RebuildRenderEnvironment (stdcall): the render
 * configuration comes by value after this, so its flags dword is the second stack argument */
#define FN_GFX_INIT_ENGINE 18c05220
#define FN_GFX_REBUILD_RENDER 18c05cd0

/* the right-button drag in the map's input handler: the test whether dragging may scroll
 * (BorderScroll off, or not fullscreen), and where dragging goes on (a config hook) */
#define HOOK_DRAG_SCROLL_TEST 004c8287
#define DRAG_SCROLL_ALLOWED 0x4c829bu
/* the map input handler's this (EBX) during the drag: the press point in
 * client pixels */
#define DRAG_PRESS_X 0x98u
#define DRAG_PRESS_Y 0x9cu
/* scroll mode set; FixCursor and the jump to the middle follow */
#define HOOK_DRAG_START 004c82dc
/* a move while scrolling: pointer in ECX, ESI (client pixels); the distance
 * goes to EDI and [EBP+8], and the camera moves from DRAG_MOVE_CAMERA on */
#define HOOK_DRAG_MOVE 004c8378
#define DRAG_MOVE_CAMERA 0x4c83b2u
#define HOOK_DRAG_RECENTER 004c83cc      /* the pointer back to the middle */
#define HOOK_DRAG_RELEASE 004c8762       /* the pointer back to the press point */
#define DRAG_DONE 0x4ca47du              /* the handler's common exit */

/* the startup path's block that queues the Ubisoft logo, the Blue Byte logo and S4.bik;
 * the main menu is queued after it, where the game goes when its video flag is off */
#define HOOK_QUEUE_VIDEOS 004eb2d4
#define QUEUE_MAIN_MENU 0x4eb381u

/* f_004ec270 builds GfxEngine's render flags in EAX (bit 0 landscape, bit 1 objects on the
 * card); here the objects bit is set, and the game later writes the flags back into its
 * settings. 0x7b8e70: GfxEngine refused hardware objects (InitEngine error 0x1b). */
#define HOOK_RENDER_FLAGS 004ec3ec
#define HW_OBJECTS_REFUSED 0x7b8e70u

#endif
