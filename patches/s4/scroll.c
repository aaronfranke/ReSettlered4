/* Scrolling with the right button (docs/game-notes.md, Scrolling).
 *
 * drag_scroll: the game lets dragging scroll only when BorderScroll is
 * off or the game is not fullscreen (the test at 0x4c8287), and the
 * runtime's window counts as fullscreen to the game, so with border
 * scrolling switched on in the options, dragging did nothing and every
 * release ended as an unexpected right click. On (the default), dragging
 * scrolls whatever the setting; border scrolling keeps working.
 *
 * drag_board: the game scrolls by how far the pointer moved from the
 * middle of the screen, puts it back there every frame, keeps the drawn
 * pointer frozen, and puts the pointer back where the button went down
 * on release. On (the default), the right button grabs the map as in
 * ReSettlered II: the map follows the pointer, which moves freely and
 * stays where it was let go, so the map can be pushed along in strokes.
 * The game still enters its scroll mode, so letting go is not taken for
 * a right click (with soldiers selected, a command). Off, scrolling is
 * the game's. */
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
