/* Right-button drag scrolling, also with scrolling at the screen border.
 *
 * Holding the right button and moving the mouse scrolls the map
 * (docs/game-notes.md, Scrolling). The game allows that only when
 * BorderScroll is off or the game is not fullscreen (the test at
 * 0x4c8287), and the runtime's window counts as fullscreen to the game:
 * with border scrolling switched on in the options, dragging did nothing
 * and every release ended as an unexpected right click. With the patch on
 * (drag_scroll, the default) dragging scrolls whatever the setting, as it
 * would in a windowed game; border scrolling keeps working. Off, the game
 * decides as it shipped. */
#include "addr.h"
#include "patchlist.h"

MOD_HOOK(HOOK_DRAG_SCROLL_TEST)
{
    return patch_on(P_DRAG_SCROLL) ? DRAG_SCROLL_ALLOWED : 0;
}

MOD("drag_scroll", 0);
