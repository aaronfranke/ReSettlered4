/* Software rendering for landscape and objects.
 *
 * GfxEngine draws landscape and objects with Direct3D when the render
 * flags it is started with say so; S4_Main sets them from the settings
 * LandscapeHardware and ObjectHardware, which the GOG copy ships as 1.
 * The runtime draws that path on the graphics card. With software_render
 * on, or without a card SDL_GPU can use (render_on_gpu), GfxEngine is
 * started with both flags cleared and uses its own software renderer,
 * whatever the options say. Only the copy passed to GfxEngine changes:
 * the settings stay as they are, because the game saves GameSettings.cfg
 * whenever a value changes, also during the graphics start, and a cleared
 * setting would end up in the player's file. Otherwise GfxEngine gets the
 * flags as they are. */
#include "addr.h"
#include "patchlist.h"

#define RENDER_HARDWARE_FLAGS 3u

static void clear_hardware_flags(void)
{
    /* [ESP] the return address, then this, then the configuration,
     * whose second dword (0x7b939c in S4_Main's copy) holds the flags */
    uint32_t flags = ESP + 12;
    WD(flags, RD(flags) & ~RENDER_HARDWARE_FLAGS);
}

MOD_REPLACE(FN_GFX_INIT_ENGINE)
{
    if (!render_on_gpu())
        clear_hardware_flags();
    MOD_ORIGINAL(FN_GFX_INIT_ENGINE);
}

MOD_REPLACE(FN_GFX_REBUILD_RENDER)
{
    if (!render_on_gpu())
        clear_hardware_flags();
    MOD_ORIGINAL(FN_GFX_REBUILD_RENDER);
}

MOD("software_render", 0);
