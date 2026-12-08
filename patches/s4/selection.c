#include "addr.h"
#include "mod.h"

MOD_HOOK(HOOK_SELECTION_OUTLINE)
{
    if (!settings_get("gpu_selection_outline", 1))
        return 0;
    uint32_t wrapper = RD(ECX + GFX_SCENE_WRAPPER);
    uint32_t surface = RD(wrapper + GFX_WRAPPER_SURFACE);
    if (ddraw_gpu_outline(surface, EAX, RW(SELECTION_COLOR)))
        return SELECTION_OUTLINE_DONE;
    return 0;
}

MOD("gpu_selection_outline", 0);
