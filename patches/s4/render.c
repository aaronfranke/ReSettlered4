/* software_render, or no usable card: GfxEngine starts with its hardware flags cleared and
 * renders in software. Only its copy of the flags changes, since the game saves its settings. */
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
