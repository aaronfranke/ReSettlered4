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

/* GfxEngine's f_18c10520 after its table of mode sizes: the size in EBP x EBX, ESI its copy
 * of the render configuration with the mode index (Screenmode) at +8 */
#define HOOK_GFX_MODE_SIZE 18c106c7
#define RENDER_CONFIG_MODE 8u
#define MODE_FOR_CHOSEN_SIZE 3u          /* 1280x1024, the game's largest choice */

/* The graphics panel, dialog 0x24 of the people's GUI set (docs/game-notes.md, Graphics
 * options): the set goes to f_004c6f10 in EDX here */
#define HOOK_GUI_SET_LOADED 004c6333
#define GFX_PANEL 0x24u
/* its controls: titles, radios and their labels, lines and tree pictures */
#define GFX_TITLE_RES 0x480u
#define GFX_LABEL_ROW1 0x481u            /* 0x482, 0x483: the three mode rows */
#define GFX_RADIO_ROW1 0x48du            /* 0x48e, 0x48f */
#define GFX_RADIO_TEX_LOW 0x490u
#define GFX_RADIO_TEX_HIGH 0x491u
#define GFX_RADIO_OBJ_SW 0x492u
#define GFX_RADIO_OBJ_HW 0x493u
#define GFX_RADIO_LSC_SW 0x494u
#define GFX_RADIO_LSC_HW 0x495u
#define GFX_CHECK_FILTER 0x496u
#define GFX_LABEL_TEX_HIGH 0x484u
#define GFX_LABEL_TEX_LOW 0x485u
#define GFX_TITLE_OBJ 0x486u
#define GFX_LABEL_OBJ_HW 0x487u
#define GFX_LABEL_OBJ_SW 0x488u
#define GFX_TITLE_LSC 0x489u
#define GFX_LABEL_LSC_HW 0x48au
#define GFX_LABEL_LSC_SW 0x48bu
#define GFX_LABEL_FILTER 0x48cu
#define GFX_LINE_LOWER 0x497u
#define GFX_LINE_UPPER 0x498u
#define GFX_LABEL_TEX 0x499u
#define GFX_TREE_TEX 0x49au
#define GFX_TREE_FILTER 0x49bu
/* pictures of the set: the arrows of a list (dialog 0x21), up and down, each with its
 * pressed picture */
#define PIC_ARROW_UP 0x20eu
#define PIC_ARROW_UP_PRESSED 0x20fu
#define PIC_ARROW_DOWN 0x210u
#define PIC_ARROW_DOWN_PRESSED 0x211u
/* the thumb up of the set's yes and no questions (dialogs 0x22 and 0x2b) */
#define PIC_THUMB_UP 0xaau
#define PIC_THUMB_UP_PRESSED 0xabu
/* the panel's code: labels, refresh, and the click dispatch with EDX the control id
 * (EBX 0), its common exit and the cases this patch sends clicks on to */
#define FN_PANEL_LABELS 00565150
#define FN_PANEL_REFRESH 00564dd0
#define HOOK_PANEL_CLICK 00565446
#define PANEL_CLICK_DONE 0x565a75u
#define PANEL_CASE_LSC_SW 0x565737u      /* option 1, landscape in software */
#define PANEL_CASE_LSC_HW 0x5657bau      /* option 1, landscape on the card */
#define PANEL_BUSY 0xa30ca0u             /* byte: the refresh is selecting, clicks wait */
#define GUI_OBJECT 0xa32a0cu             /* the in-game IGuiEngine */
#define PANEL_OPTIONS 0xa32a04u          /* the map handler's object with the options */
#define OPT_MODE 0xe8u
#define OPT_LANDSCAPE 0xf8u
#define GAME_LANGUAGE 0x7b8d48u          /* 1 German */
#define SCREENMODE 0x7b8d88u             /* the GameSettings value Screenmode */
#define FN_SAVE_SETTINGS 0x4bf870u       /* writes Config\GameSettings.cfg, no arguments */
/* IGuiEngine's imports, each stdcall (this, dialog, control[, value]) */
#define IMP_GUI_SET_TEXT 0x5c127cu
#define IMP_GUI_SELECT 0x5c12b8u
#define IMP_GUI_RESET_RADIOS 0x5c1290u
#define IMP_GUI_ENABLE 0x5c1298u

#endif
