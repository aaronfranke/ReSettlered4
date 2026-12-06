/* The picture on the host: an SDL3 window showing what the game presents
 * through DirectDraw, and the screenshot file for tests.
 *
 * SDL is called from the thread that runs guest code, inside the native
 * functions that present (Flip, Blt to the primary surface) and read the
 * message queue. Without --headless the window opens with the game's
 * first display mode. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int mode_w, mode_h, tex_w, tex_h;

/* the last frame, for the screenshot */
static uint16_t *last_frame;
static int last_w, last_h;
static bool last_saved;
static bool cursor_shown = true;  /* applied when the window opens */

/* The largest whole multiple of the mode that fits 80% of the desktop:
 * an 800x600 menu would be tiny on a modern screen at 1:1. */
static int window_scale(int w, int h)
{
    const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    int scale = 1;
    while (dm && (scale + 1) * w <= dm->w * 4 / 5 && (scale + 1) * h <= dm->h * 4 / 5)
        scale++;
    return scale;
}

void video_set_mode(int w, int h)
{
    mode_w = w;
    mode_h = h;
    if (opt.headless)
        return;
    if (!window) {
        if (!SDL_Init(SDL_INIT_VIDEO))
            fatal("SDL_Init: %s", SDL_GetError());
        int s = window_scale(w, h);
        if (!SDL_CreateWindowAndRenderer("The Settlers IV", w * s, h * s, SDL_WINDOW_RESIZABLE, &window, &renderer))
            fatal("SDL window: %s", SDL_GetError());
        video_show_cursor(cursor_shown);
    }
    /* the frame keeps its aspect and fills the window, with bars if needed */
    SDL_SetRenderLogicalPresentation(renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    rt_log("display mode %dx%d", w, h);
}

void video_present_rgb565(uint32_t pixels, int pitch, int w, int h)
{
    if (!last_frame || last_w != w || last_h != h) {
        free(last_frame);
        last_frame = malloc((size_t)w * h * 2);
        if (!last_frame)
            fatal("out of memory for a %dx%d frame", w, h);
        last_w = w;
        last_h = h;
    }
    last_saved = false;
    for (int y = 0; y < h; y++)
        memcpy(last_frame + (size_t)y * w, MEM + pixels + (uint32_t)(y * pitch), (size_t)w * 2);
    if (!renderer)
        return;
    if (!texture || tex_w != w || tex_h != h) {
        if (texture)
            SDL_DestroyTexture(texture);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (!texture)
            fatal("SDL texture: %s", SDL_GetError());
        /* pixel art: no smoothing when scaled */
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
        tex_w = w;
        tex_h = h;
    }
    SDL_UpdateTexture(texture, NULL, last_frame, w * 2);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    video_pump();
}

static int clamp_i(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

/* The game draws its own pointer and hides the system one; the host
 * pointer follows ShowCursor and SetCursor the same way. */
void video_show_cursor(bool show)
{
    cursor_shown = show;
    if (!window)
        return;
    if (show)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

void video_pump(void)
{
    /* the game pumps its queue every frame, so a test run ends here */
    if (opt.exit_after_ms && SDL_GetTicks() >= opt.exit_after_ms) {
        rt_log("--exit-after %u reached", opt.exit_after_ms);
        exit(0);
    }
    if (!window)
        return;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
            /* the game decides what closing means, as with Alt+F4 */
            window_post(0x10, 0, 0);    /* WM_CLOSE */
            break;
        case SDL_EVENT_MOUSE_MOTION:
            SDL_ConvertEventToRenderCoordinates(renderer, &e);
            window_mouse_move(clamp_i((int)e.motion.x, mode_w), clamp_i((int)e.motion.y, mode_h));
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            /* SDL numbers left, middle, right; Windows left, right, middle */
            int b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1
                    : e.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
            SDL_ConvertEventToRenderCoordinates(renderer, &e);
            window_mouse_move(clamp_i((int)e.button.x, mode_w), clamp_i((int)e.button.y, mode_h));
            window_mouse_button(b, e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            break;
        }
        default:
            break;
        }
    }
}

/* 24-bit bottom-up BMP: no library needed, and every viewer opens it */
void video_save_screenshot(void)
{
    /* a stop calls this, and exit() then again */
    if (!opt.screenshot || !last_frame || last_saved)
        return;
    last_saved = true;
    FILE *f = fopen(opt.screenshot, "wb");
    if (!f) {
        rt_log("cannot write the screenshot %s", opt.screenshot);
        return;
    }
    uint32_t row = ((uint32_t)last_w * 3 + 3) & ~3u, size = 54 + row * (uint32_t)last_h;
    uint8_t hdr[54] = {'B', 'M'};
    uint32_t v[] = {size, 0, 54, 40, (uint32_t)last_w, (uint32_t)last_h};
    memcpy(hdr + 2, &v[0], 4);
    memcpy(hdr + 10, &v[2], 4);
    memcpy(hdr + 14, &v[3], 4);
    memcpy(hdr + 18, &v[4], 4);
    memcpy(hdr + 22, &v[5], 4);
    hdr[26] = 1;    /* planes */
    hdr[28] = 24;   /* bits per pixel */
    fwrite(hdr, 1, sizeof hdr, f);
    uint8_t *line = calloc(1, row);
    for (int y = last_h - 1; y >= 0; y--) {
        for (int x = 0; x < last_w; x++) {
            uint16_t p = last_frame[(size_t)y * last_w + x];
            uint8_t r = (uint8_t)((p >> 11) & 31), g = (uint8_t)((p >> 5) & 63), b = (uint8_t)(p & 31);
            line[3 * x] = (uint8_t)(b << 3 | b >> 2);
            line[3 * x + 1] = (uint8_t)(g << 2 | g >> 4);
            line[3 * x + 2] = (uint8_t)(r << 3 | r >> 2);
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    rt_log("screenshot %dx%d written to %s", last_w, last_h, opt.screenshot);
}
