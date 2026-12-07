/* Scrolling with the right button (docs/game-notes.md, Scrolling): drag_scroll lets dragging
 * scroll with border scrolling on, drag_board makes the button grab the map as in ReSettlered II. */
#include "addr.h"
#include "patchlist.h"

/* the pointer at the last move while grabbing, in client pixels */
static int last_x, last_y;

static bool grabbing(void) { return patch_on(P_DRAG_BOARD); }

MOD_HOOK(HOOK_DRAG_SCROLL_TEST)
{
    return patch_on(P_DRAG_SCROLL) ? DRAG_SCROLL_ALLOWED : 0;
}

/* scroll mode is set just before; the distance moved below the game's
 * 4-pixel threshold counts too, from the press point on */
MOD_HOOK(HOOK_DRAG_START)
{
    if (!grabbing())
        return 0;
    last_x = (int)RD(EBX + DRAG_PRESS_X);
    last_y = (int)RD(EBX + DRAG_PRESS_Y);
    return DRAG_DONE;
}

MOD_HOOK(HOOK_DRAG_MOVE)
{
    if (!grabbing())
        return 0;
    int x = (int)ECX, y = (int)ESI;
    /* the camera moves against the pointer, so the map goes with it */
    EDI = (uint32_t)(last_x - x);
    WD(EBP + 8, (uint32_t)(last_y - y));
    last_x = x;
    last_y = y;
    return DRAG_MOVE_CAMERA;
}

MOD_HOOK(HOOK_DRAG_RECENTER)
{
    return grabbing() ? DRAG_DONE : 0;
}

MOD_HOOK(HOOK_DRAG_RELEASE)
{
    return grabbing() ? DRAG_DONE : 0;
}

MOD("drag_board", 0);
