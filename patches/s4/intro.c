#include "addr.h"
#include "patchlist.h"

MOD_HOOK(HOOK_QUEUE_VIDEOS)
{
    return patch_on(P_SKIP_INTRO) ? QUEUE_MAIN_MENU : 0;
}

MOD("skip_intro", 0);
