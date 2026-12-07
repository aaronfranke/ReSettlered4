/* The launcher window (docs/launcher.md). Only the program's own files include this, never
 * the game code TinyCC compiles, so it may use SDL. */
#ifndef S4R_LAUNCHER_H
#define S4R_LAUNCHER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* launcher_de.c, launcher_en.c: the window's texts, UTF-8, in the language
 * of the system (German or English) or the one chosen in the window */
typedef enum {
    T_SUBTITLE,
    T_QUIT,
    T_BACK,
    T_NEXT,
    T_OK,
    T_ERROR,
    T_WELCOME_TITLE,
    T_WELCOME_TEXT,
    T_WELCOME_FOLDER,
    T_CHOOSE_FOLDER,
    T_NO_GAME,              /* %s: the folder */
    T_TRANSLATE_TITLE,
    T_TRANSLATE_TEXT,
    T_TRANSLATE_FAILED,
    T_HOT_TITLE,
    T_HOT_TEXT,             /* %d of %d files */
    T_HOT_FAILED,
    T_TRANSLATED,
    T_PLAY,
    T_SETTINGS,
    T_PATCHES,
    T_TOOLS,
    T_GAME_AT,              /* %s: the folder */
    T_GAME_FAILED,
    T_GAME_CRASHED,         /* %d: the exit code */
    T_SEE_LOG,
    T_SETTINGS_TEXT,
    T_SET_LANGUAGE,
    T_SET_RENDERER,         /* %s: T_RENDER_GPU or T_RENDER_SOFTWARE */
    T_RENDER_GPU,
    T_RENDER_SOFTWARE,
    T_SET_LOG,              /* %s: T_LOG_NORMAL, T_LOG_DETAILED or T_LOG_EVERYTHING */
    T_LOG_NORMAL,
    T_LOG_DETAILED,
    T_LOG_EVERYTHING,
    T_PATCHES_TEXT,
    T_GROUP_COMFORT,
    T_PATCH_DRAG_SCROLL,
    T_PATCH_DRAG_SCROLL_HINT,
    T_PATCH_DRAG_BOARD,
    T_PATCH_DRAG_BOARD_HINT,
    T_PATCH_SKIP_INTRO,
    T_PATCH_SKIP_INTRO_HINT,
    T_PATCH_NO_RENDER_MIX,
    T_PATCH_NO_RENDER_MIX_HINT,
    T_PATCH_MODERN_DISPLAY,
    T_PATCH_MODERN_DISPLAY_HINT,
    T_TOOLS_TEXT,
    T_CHANGE_FOLDER,
    T_RETRANSLATE,
    T_OPEN_SAVES,
    T_OPEN_DATA,
    T_OPEN_LOG,
    T_OPEN_LOG_SHORT,
    T_LANGUAGE_TITLE,
    T_SET_GAME_LANGUAGE,    /* %s: the language's own name */
    T_GAME_LANGUAGE_TITLE,
    T_AS_INSTALLED,         /* %s: the copy's own language */
    T_COUNT
} Text;

extern const char *const launcher_de[T_COUNT], *const launcher_en[T_COUNT];
const char *tr(Text t);

/* s4pics.c: the menu pictures of the player's copy (docs/game-notes.md,
 * Menu pictures), as ARGB with alpha 0 where the game draws other pictures */
typedef struct {
    int w, h;
    uint32_t *argb;
} Picture;
bool pictures_open(const char *game_dir);
void pictures_close(void);
bool picture_load(int index, Picture *p);
/* whether gfx.lib or game.lib at path holds a file of that name */
bool lib_has(const char *path, const char *name);
void picture_free(Picture *p);
void picture_draw(Picture *p, const Picture *q, int x, int y);

/* drawn.c: the scroll's roll, sheet and rod and a wooden bar, drawn */
bool drawn_roll(Picture *p);
bool drawn_sheet(Picture *p);
bool drawn_rod(Picture *p);
bool drawn_bar(Picture *p, bool pressed);

/* The window: returns the program's exit code once the player quits. */
int launcher_run(int argc, char **argv);

#endif
