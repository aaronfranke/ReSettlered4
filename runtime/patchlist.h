/* The patches a player can switch. Each is a key in settings.ini (or
 * --set key=0/1). A patch that is off leaves the game as it shipped: the
 * patch code reads its key and falls through to the original function. */
#ifndef S4R_PATCHLIST_H
#define S4R_PATCHLIST_H

#include "mod.h"

typedef enum {
    P_SOFTWARE_RENDER,
    P_DRAG_SCROLL,
    P_DRAG_BOARD,
    P_COUNT
} PatchId;

typedef struct {
    const char *key;
    int fallback;               /* the value when settings.ini has none */
} PatchDef;

static const PatchDef patch_defs[P_COUNT] = {
    /* the game's own software renderer for landscape and objects; off,
     * the Direct3D path draws on the graphics card, or in software anyway
     * when there is no card SDL_GPU can use (patches/s4/render.c) */
    [P_SOFTWARE_RENDER] = {"software_render", 0},
    /* scrolling by dragging with the right button also when scrolling at
     * the screen border is on (patches/s4/scroll.c) */
    [P_DRAG_SCROLL] = {"drag_scroll", 1},
    /* the right button grabs the map, as in ReSettlered II: the map
     * follows the pointer, which stays free (patches/s4/scroll.c) */
    [P_DRAG_BOARD] = {"drag_board", 1},
};

static inline int patch_get(PatchId p) { return settings_get(patch_defs[p].key, patch_defs[p].fallback); }
static inline bool patch_on(PatchId p) { return patch_get(p) != 0; }

#endif
