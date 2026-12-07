/* The launcher window's drawing kit (ui.c). Pages are drawn anew each frame and a
 * button says it was clicked as it is drawn; design pixels of 800x600, scaled. */
#ifndef S4R_UI_H
#define S4R_UI_H

#include <stdbool.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#define UI_W 800
#define UI_H 600

typedef enum {
    FONT_BODY,
    FONT_SMALL,
    FONT_BUTTON,
    FONT_PAGE,                  /* page and window titles */
    FONT_TITLE,                 /* "ReSettlered IV", Roman capitals like the game's logo */
    FONT_TINY,                  /* the game's small lines at the foot of its menus */
    FONT_COUNT
} UiFont;

typedef struct {
    uint8_t r, g, b, a;
} UiColor;

#define UI_TEXT  ((UiColor){0xf6, 0xf2, 0xe6, 0xff})
#define UI_MUTED ((UiColor){0xd0, 0xc8, 0xae, 0xff})
#define UI_GOLD  ((UiColor){0xff, 0xd2, 0x5a, 0xff})
#define UI_ERROR ((UiColor){0xff, 0xa0, 0x88, 0xff})
#define UI_INK ((UiColor){0x3c, 0x24, 0x0c, 0xff})
#define UI_INK_RED ((UiColor){0x8c, 0x1c, 0x0c, 0xff})
/* the yellow of the game's copyright and version lines */
#define UI_GAME_YELLOW ((UiColor){0xf8, 0xfc, 0x00, 0xff})

typedef enum {
    BUTTON_BRONZE,
    BUTTON_RED,                 /* leaving and cancelling */
} UiButtonStyle;

bool ui_open(const char *title);
void ui_close(void);
/* Draws into a window and renderer made elsewhere (the game's, for the Patches page in
 * the game) without a logical presentation; ui_detach frees only what ui_attach made. */
bool ui_attach(SDL_Window *w, SDL_Renderer *r);
void ui_detach(void);
SDL_Window *ui_window(void);

/* every event goes here before the frame that reacts to it */
void ui_event(const SDL_Event *e);
void ui_begin(void);
/* true when the frame handled input, so the next one should follow at once
 * to show what it changed */
bool ui_end(void);
/* k was pressed since the last frame, and no focused button took it */
bool ui_key(SDL_Keycode k);
/* for test scripts: a click at x, y (design pixels), a key, and a
 * screenshot of the next frame as a BMP file */
void ui_click(float x, float y);
void ui_press(SDL_Keycode k);
void ui_shot(const char *path);

/* Darkens what is drawn so far, for a window above the page; buttons drawn
 * while ui_block is on do nothing and take no focus. */
void ui_dim(void);
void ui_block(bool on);
/* widgets drawn while ui_disabled is on are grey and do nothing */
void ui_disabled(bool on);

/* Text: x, y is the top left of the line, with a dark shadow so it reads
 * on the stone. Returns the width. */
float ui_text(UiFont f, float x, float y, UiColor c, const char *s);
/* in gold, light at the top of the letters and deeper below */
float ui_gold(UiFont f, float x, float y, const char *s);
float ui_text_width(UiFont f, const char *s);
float ui_line_height(UiFont f);
void ui_title(float x, float y, const char *s);
float ui_title_width(const char *s);
/* Text wrapped at width w, at spaces or, for a long path, anywhere;
 * returns the height it takes. ui_paragraph_height only measures. */
float ui_paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s);
float ui_paragraph_height(UiFont f, float w, const char *s);

/* fractal noise from about 0.1 to 0.9, around 0.48 */
float ui_noise(float x, float y, int seed);

/* A picture of the game (ARGB with alpha) as a texture, and drawing one */
SDL_Texture *ui_texture(const uint32_t *argb, int w, int h);
void ui_image(SDL_Texture *t, float x, float y, float w, float h);
/* the part sx, sy, sw, sh of t (texels) into x, y, w, h */
void ui_image_part(SDL_Texture *t, float sx, float sy, float sw, float sh, float x, float y, float w, float h);
/* text without the shadow, as ink on the game's parchment */
void ui_ink(bool on);
/* One of the game's button pictures: up, or down while pressed, drawn a pixel up
 * and left as the game does; the label in the game's white letters. */
bool ui_picture_button(float x, float y, float w, float h, SDL_Texture *up, SDL_Texture *down, const char *label);

/* the logo (assets/icon-256.png, built in), size design pixels square */
void ui_logo(float x, float y, float size);

/* Moss green stone in a gold frame with gems at the corners; a title goes on a
 * bronze plate on its top edge. Returns the y where the inside starts. */
float ui_frame(float x, float y, float w, float h, const char *title);
/* a darker recess in a panel, for text or a list */
void ui_well(float x, float y, float w, float h);
/* true when clicked, or chosen with the keyboard (Tab, then Enter) */
bool ui_button(float x, float y, float w, float h, const char *label, UiButtonStyle style);
/* a box with a label beside it; flips *on when clicked */
bool ui_checkbox(float x, float y, float w, const char *label, bool *on);
/* fraction from 0 to 1, or below 0 for a task of unknown length */
void ui_progress(float x, float y, float w, float h, float fraction);

#endif
