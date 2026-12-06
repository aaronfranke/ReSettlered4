/* Game addresses the patches use, for S4_Main.exe 2.50.1516 (GOG). Each is
 * documented in docs/game-notes.md. Function addresses are 8 hex digits
 * without 0x, for MOD_REPLACE and MOD_ORIGINAL. */
#ifndef S4R_ADDR_H
#define S4R_ADDR_H

/* builds the render flags (0x7b939c) from the settings and starts
 * GfxEngine with InitEngine; runs for every graphics mode change */
#define FN_GFX_START 004ec270
/* the settings' current values of LandscapeHardware and ObjectHardware */
#define CFG_LANDSCAPE_HARDWARE 0x7b8d28u
#define CFG_OBJECT_HARDWARE 0x7b8db8u

#endif
