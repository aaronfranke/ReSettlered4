/* no_render_mix, always on: with the landscape on the card, the objects go there too. In
 * the mix GfxEngine reads every frame back from the card; the game itself starts a fresh
 * install so. */
#include "addr.h"
#include "mod.h"

#define FLAG_LANDSCAPE_HW 1u
#define FLAG_OBJECTS_HW 2u

MOD_HOOK(HOOK_RENDER_FLAGS)
{
    if ((EAX & FLAG_LANDSCAPE_HW) && !RD(HW_OBJECTS_REFUSED))
        EAX |= FLAG_OBJECTS_HW;
    return 0;
}

MOD("no_render_mix", 0);
