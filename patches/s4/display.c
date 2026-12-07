/* modern_display: the rebuilt graphics panel and the size the player chose from the monitor's
 * modes. The game keeps Screenmode 3, so with the patch off it runs at 1280x1024 as it
 * shipped and shows its own panel. */
#include <string.h>

#include "addr.h"
#include "patchlist.h"


MOD_HOOK(HOOK_GFX_MODE_SIZE)
{
    int w = settings_get(SET_DISPLAY_WIDTH, 0), h = settings_get(SET_DISPLAY_HEIGHT, 0);
    /* the runtime's DirectDraw takes modes up to 4096 lines and columns */
    if (!patch_on(P_MODERN_DISPLAY) || RD(ESI + RENDER_CONFIG_MODE) != MODE_FOR_CHOSEN_SIZE || w < 640 || h < 480 ||
        w > 4096 || h > 4096)
        return 0;
    EBP = (uint32_t)w;
    EBX = (uint32_t)h;
    return 0;
}

/* The GUI set's format (docs/game-notes.md, Graphics options) */
#define SET_DIALOGS 4u                  /* dword: how many */
#define SET_SIZE 12u
#define SET_OFFSETS 16u                 /* a dword per dialog, from the set's start */
#define DIALOG_CONTROLS 12u             /* word */
#define DIALOG_HEAD 14u
#define CONTROL 36u
#define C_X 2u
#define C_Y 4u
#define C_W 6u
#define C_H 8u
#define C_PIC 10u
#define C_ID 12u
#define C_PIC_PRESSED 16u
#define C_TIP 22u
#define C_TIP_EXT 24u
#define C_TYPE 26u                      /* byte */
#define C_GROUP 30u                     /* word, the radio group */
#define TYPE_BUTTON 0x00u
#define TYPE_RADIO 0x02u
#define TYPE_TEXT 0x04u

/* the five controls the panel gains, as offsets from the first free id */
enum { NEW_UP, NEW_DOWN, NEW_RADIO_WINDOW, NEW_LABEL_WINDOW, NEW_APPLY, NEW_COUNT };
static uint32_t new_first;

/* Where every control goes (x, y, width; -1 keeps it): resolutions with arrows, display
 * mode, renderer with texture quality and filtering, Apply (owner, 2026-12-07) */
static const struct {
    uint16_t id;
    int16_t x, y, w;
} layout[] = {
    {GFX_TITLE_RES, 25, 8, -1},
    {GFX_RADIO_ROW1, 30, 32, -1},
    {GFX_RADIO_ROW1 + 1, 30, 52, -1},
    {GFX_RADIO_ROW1 + 2, 30, 72, -1},
    {GFX_LABEL_ROW1, 55, 31, 105},
    {GFX_LABEL_ROW1 + 1, 55, 51, 105},
    {GFX_LABEL_ROW1 + 2, 55, 71, 105},
    {GFX_LINE_UPPER, 15, 95, -1},
    {GFX_TITLE_LSC, 25, 102, -1},
    {GFX_RADIO_LSC_SW, 30, 126, -1},
    {GFX_LABEL_LSC_SW, 55, 125, 140},
    {GFX_RADIO_LSC_HW, 30, 146, -1},
    {GFX_LABEL_LSC_HW, 55, 145, 55},
    {GFX_LINE_LOWER, 15, 170, -1},
    {GFX_TITLE_OBJ, 25, 177, -1},
    {GFX_RADIO_OBJ_HW, 30, 201, -1},
    {GFX_LABEL_OBJ_HW, 55, 200, 140},
    {GFX_RADIO_OBJ_SW, 30, 221, -1},
    {GFX_LABEL_OBJ_SW, 55, 220, 140},
    {GFX_TREE_TEX, 36, 240, -1},
    {GFX_LABEL_TEX, 60, 243, 140},
    {GFX_RADIO_TEX_LOW, 60, 265, -1},
    {GFX_LABEL_TEX_LOW, 80, 264, 45},
    {GFX_RADIO_TEX_HIGH, 128, 265, -1},
    {GFX_LABEL_TEX_HIGH, 148, 264, 50},
    {GFX_TREE_FILTER, 36, 284, -1},
    {GFX_CHECK_FILTER, 60, 288, -1},
    {GFX_LABEL_FILTER, 80, 289, 120},
};

static uint32_t control_of(uint32_t dialog, uint32_t id)
{
    uint32_t n = RW(dialog + DIALOG_CONTROLS);
    for (uint32_t k = 0; k < n; k++)
        if (RW(dialog + DIALOG_HEAD + k * CONTROL + C_ID) == id)
            return dialog + DIALOG_HEAD + k * CONTROL;
    return 0;
}

static bool id_used(uint32_t set, uint32_t id)
{
    for (uint32_t i = 0; i < RD(set + SET_DIALOGS); i++)
        if (control_of(set + RD(set + SET_OFFSETS + 4 * i), id))
            return true;
    return false;
}

/* a control of the panel made from one of its own */
static void add_control(uint32_t at, uint32_t from, uint32_t id, uint8_t type, int x, int y, int w, int h, uint32_t pic,
                        uint32_t pressed)
{
    memcpy(MEM + at, MEM + from, CONTROL);
    WW(at + C_ID, id);
    WB(at + C_TYPE, type);
    WW(at + C_X, x);
    WW(at + C_Y, y);
    WW(at + C_W, w);
    WW(at + C_H, h);
    WW(at + C_TIP, 0xffff);
    WW(at + C_TIP_EXT, 0xffff);
    if (type != TYPE_RADIO)
        WW(at + C_GROUP, 0);
    if (pic) {
        WW(at + C_PIC, pic);
        WW(at + C_PIC_PRESSED, pressed);
    }
}

/* The set as the game loaded it, or a copy with the panel rebuilt: five more controls in
 * dialog 0x24, the dialogs after it moved by as much. */
static uint32_t rebuild_set(uint32_t set)
{
    uint32_t count = RD(set + SET_DIALOGS), size = RD(set + SET_SIZE), panel = 0;
    for (uint32_t i = 0; i < count && !panel; i++)
        if (control_of(set + RD(set + SET_OFFSETS + 4 * i), GFX_TITLE_RES))
            panel = set + RD(set + SET_OFFSETS + 4 * i);
    if (!panel)
        return set;
    for (new_first = 0x480; new_first < 0xfff0; new_first++) {
        uint32_t k = 0;
        while (k < NEW_COUNT && !id_used(set, new_first + k))
            k++;
        if (k == NEW_COUNT)
            break;
    }
    uint32_t n = RW(panel + DIALOG_CONTROLS), end = panel + DIALOG_HEAD + n * CONTROL - set;
    uint32_t extra = NEW_COUNT * CONTROL, copy = guest_alloc(size + extra);
    memcpy(MEM + copy, MEM + set, end);
    memcpy(MEM + copy + end + extra, MEM + set + end, size - end);
    WD(copy + SET_SIZE, size + extra);
    for (uint32_t i = 0; i < count; i++)
        if (RD(copy + SET_OFFSETS + 4 * i) >= end)
            WD(copy + SET_OFFSETS + 4 * i, RD(copy + SET_OFFSETS + 4 * i) + extra);
    panel += copy - set;
    WW(panel + DIALOG_CONTROLS, n + NEW_COUNT);
    for (size_t i = 0; i < sizeof layout / sizeof *layout; i++) {
        uint32_t c = control_of(panel, layout[i].id);
        if (!c)
            continue;
        WW(c + C_X, layout[i].x);
        WW(c + C_Y, layout[i].y);
        if (layout[i].w >= 0)
            WW(c + C_W, layout[i].w);
    }
    uint32_t radio = control_of(panel, GFX_RADIO_LSC_HW), label = control_of(panel, GFX_LABEL_LSC_HW);
    uint32_t at = copy + end;
    add_control(at, radio, new_first + NEW_UP, TYPE_BUTTON, 170, 28, 24, 24, PIC_ARROW_UP, PIC_ARROW_UP_PRESSED);
    add_control(at + CONTROL, radio, new_first + NEW_DOWN, TYPE_BUTTON, 170, 68, 24, 24, PIC_ARROW_DOWN,
                PIC_ARROW_DOWN_PRESSED);
    add_control(at + 2 * CONTROL, radio, new_first + NEW_RADIO_WINDOW, TYPE_RADIO, 112, 146, 17, 17, 0, 0);
    add_control(at + 3 * CONTROL, label, new_first + NEW_LABEL_WINDOW, TYPE_TEXT, 137, 145, 60, 20, 0, 0);
    add_control(at + 4 * CONTROL, label, new_first + NEW_APPLY, TYPE_TEXT, 60, 318, 100, 20, 0, 0);
    return copy;
}

MOD_HOOK(HOOK_GUI_SET_LOADED)
{
    if (patch_on(P_MODERN_DISPLAY))
        EDX = rebuild_set(EDX);
    return 0;
}

MOD("modern_display", 0);
