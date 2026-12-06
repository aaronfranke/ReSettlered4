/* Software rendering for landscape and objects.
 *
 * GfxEngine draws landscape and objects with Direct3D when the settings
 * LandscapeHardware and ObjectHardware are 1, which the GOG copy ships.
 * The runtime's Direct3D 7 device passes the capability check but draws
 * nothing yet, so with the patch on (software_render, the default) the
 * graphics start sees both settings as 0 and the game uses its own
 * software renderer. The values go back afterwards, so the player's
 * GameSettings.cfg keeps what it had. Off, the game takes the settings as
 * they are. */
#include "addr.h"
#include "patchlist.h"

MOD_REPLACE(FN_GFX_START)
{
    if (!patch_on(P_SOFTWARE_RENDER)) {
        MOD_ORIGINAL(FN_GFX_START);
        return;
    }
    uint32_t land = RD(CFG_LANDSCAPE_HARDWARE), obj = RD(CFG_OBJECT_HARDWARE);
    WD(CFG_LANDSCAPE_HARDWARE, 0);
    WD(CFG_OBJECT_HARDWARE, 0);
    MOD_ORIGINAL(FN_GFX_START);
    WD(CFG_LANDSCAPE_HARDWARE, land);
    WD(CFG_OBJECT_HARDWARE, obj);
}

MOD("software_render", 0);
