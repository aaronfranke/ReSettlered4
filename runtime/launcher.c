/* The launcher window (docs/launcher.md): what the program for players
 * shows when it is started without a game folder, so players never need
 * the command line. Built after ReSettlered II's.
 *
 * The first start asks for the folder Die Siedler IV is installed in and
 * translates the game into gen/ in the data folder (module_tcc.c); the
 * game stays where it is. Afterwards the main page is laid out like the
 * game's main menu: a panel of moss green stone, the title at the top
 * right and a column of buttons below it, the logo where the game has its
 * figures. Settings, Patches and Tools are pages of their own. The
 * translation runs on a thread while the window shows that it is busy;
 * what goes wrong opens a window that wants an OK.
 *
 * The game runs as a process of its own: this program, started again with
 * the window's options and -g, --gen and --launched. The window hides
 * meanwhile and reads what the game prints, so it can show the runtime's
 * fatal error once the game has ended; the game appends to the same
 * resettlered4.log. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "host.h"
#include "launcher.h"
#include "module.h"
#include "patchlist.h"
#include "rt.h"
#include "ui.h"

typedef enum {
    PAGE_WELCOME,               /* first start: no game folder yet */
    PAGE_TRANSLATE,
    PAGE_MAIN,
    PAGE_SETTINGS,
    PAGE_PATCHES,
    PAGE_TOOLS,
} Page;

static Page page;
static bool first_start;
static char data_dir[1100], game_path[2048], gen_path[1200];
static int saved_argc;
static char **saved_argv;
static char status[512];          /* what the last action did, under the buttons */

/* the window above the page when something went wrong */
static struct {
    bool open;
    char text[2400];
    char detail[1500];
} modal;

static bool language_open;

/* settings.ini keys of the launcher's own */
#define SET_LANGUAGE "launcher_language"   /* 1 German, 0 English, unset: the system's */
#define SET_LOG "log"                      /* 0 normal, 1 detailed (-v for the game) */
#define SET_GAME_DIR "game_dir"

static const char *const *texts = launcher_en;

const char *tr(Text t)
{
    return texts[t] ? texts[t] : launcher_en[t];
}

static bool system_german(void)
{
    int n = 0;
    SDL_Locale **loc = SDL_GetPreferredLocales(&n);
    bool de = loc && n > 0 && loc[0]->language && !strcmp(loc[0]->language, "de");
    SDL_free(loc);
    return de;
}

static void choose_language(void)
{
    int set = settings_get(SET_LANGUAGE, -1);
    texts = (set < 0 ? system_german() : set == 1) ? launcher_de : launcher_en;
}

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
}

static void show_error(const char *text, const char *detail)
{
    modal.open = true;
    snprintf(modal.text, sizeof modal.text, "%s", text);
    snprintf(modal.detail, sizeof modal.detail, "%s", detail ? detail : "");
    rt_log("launcher: %s %s", text, detail ? detail : "");
}

/* A folder or file in the system's file manager or viewer */
static void open_path(const char *path)
{
    char url[1400] = "file://";
    size_t n = strlen(url);
#ifdef _WIN32
    url[n++] = '/';
#endif
    for (const char *p = path; *p && n + 4 < sizeof url; p++) {
        if (*p == '\\')
            url[n++] = '/';
        else if (*p == ' ') {
            memcpy(url + n, "%20", 3);
            n += 3;
        } else
            url[n++] = *p;
    }
    url[n] = 0;
    if (!SDL_OpenURL(url))
        show_error(tr(T_ERROR), SDL_GetError());
}

/* the game's folder holds the executable the configs know */
static bool is_game(const char *dir)
{
    char *exe_dir = find_file(dir, "Exe");
    char *exe = exe_dir ? find_file(exe_dir, "S4_Main.exe") : NULL;
    bool ok = exe != NULL;
    free(exe);
    free(exe_dir);
    return ok;
}

/* ---- work on a thread: the translation ---- */

static struct {
    SDL_Thread *thread;
    SDL_AtomicInt finished;
    bool ok, play_after;
    Page back;
    char err[1400];
} work;

static int SDLCALL worker(void *data)
{
    (void)data;
    work.ok = module_translate(game_path, gen_path, work.err, sizeof work.err);
    SDL_SetAtomicInt(&work.finished, 1);
    return 0;
}

static void start_game(void);

static void translate(bool play_after, Page back)
{
    work.play_after = play_after;
    work.back = back;
    work.err[0] = 0;
    page = PAGE_TRANSLATE;
    SDL_SetAtomicInt(&work.finished, 0);
    work.thread = SDL_CreateThread(worker, "translate", NULL);
    if (!work.thread)
        fatal("cannot start a thread: %s", SDL_GetError());
}

static void poll_work(void)
{
    if (!work.thread || !SDL_GetAtomicInt(&work.finished))
        return;
    SDL_WaitThread(work.thread, NULL);
    work.thread = NULL;
    page = work.back;
    if (!work.ok) {
        show_error(tr(T_TRANSLATE_FAILED), work.err);
        return;
    }
    first_start = false;
    if (work.play_after)
        start_game();
    else if (work.back == PAGE_TOOLS)
        say("%s", tr(T_TRANSLATED));
}

/* ---- the system's folder dialog ---- */

static struct {
    SDL_Mutex *lock;
    bool open, answered, chosen;
    char path[2048];
} dialog;

static char script_answer[2048];
static bool answer_pending;

/* may come on another thread */
static void SDLCALL dialog_answer(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    SDL_LockMutex(dialog.lock);
    if (files && files[0]) {
        snprintf(dialog.path, sizeof dialog.path, "%s", files[0]);
        dialog.chosen = true;
    } else if (!files) {
        rt_log("launcher: the dialog failed: %s", SDL_GetError());
    }
    dialog.answered = true;
    SDL_UnlockMutex(dialog.lock);
}

static void open_dialog(void)
{
    SDL_LockMutex(dialog.lock);
    dialog.open = true;
    dialog.answered = dialog.chosen = false;
    if (answer_pending) {
        snprintf(dialog.path, sizeof dialog.path, "%s", script_answer);
        dialog.answered = dialog.chosen = true;
        answer_pending = false;
    }
    bool answered = dialog.answered;
    SDL_UnlockMutex(dialog.lock);
    if (!answered)
        SDL_ShowOpenFolderDialog(dialog_answer, NULL, ui_window(), game_path[0] ? game_path : NULL, false);
}

static void poll_dialog(void)
{
    SDL_LockMutex(dialog.lock);
    bool done = dialog.open && dialog.answered, chosen = dialog.chosen;
    char path[2048];
    snprintf(path, sizeof path, "%s", dialog.path);
    if (done)
        dialog.open = false;
    SDL_UnlockMutex(dialog.lock);
    if (!done || !chosen)
        return;
    status[0] = 0;
    if (!is_game(path)) {
        char text[2300];
        snprintf(text, sizeof text, tr(T_NO_GAME), path);
        show_error(text, NULL);
        return;
    }
    /* another game folder needs its own translation, so it comes now and
     * not when the player presses Play */
    snprintf(game_path, sizeof game_path, "%s", path);
    settings_set_str(SET_GAME_DIR, game_path);
    rt_log("launcher: game folder %s", game_path);
    translate(false, PAGE_MAIN);
}

/* ---- test scripts ----
 * --script FILE, times in seconds from the start:
 *   2.0 click 160 200    a click at design pixels of the 800x600 window
 *   2.5 key Tab          a key, by SDL's name for it
 *   3.0 choose PATH      the answer to the next folder dialog, which then
 *                        does not open
 *   4.0 shot FILE        the next frame as a BMP file
 *   9.0 quit
 * With SDL_VIDEO_DRIVER=offscreen no window appears on the screen. */

typedef struct {
    double t;
    char action[16];
    char arg[1024];
} Step;
static Step steps[128];
static int nsteps, next_step;
static uint64_t script_start;

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        fatal("cannot open the script %s", path);
    char line[1100];
    while (fgets(line, sizeof line, f) && nsteps < (int)(sizeof steps / sizeof steps[0])) {
        Step *st = &steps[nsteps];
        int used = 0;
        if (line[0] == '#' || sscanf(line, "%lf %15s %n", &st->t, st->action, &used) < 2)
            continue;
        snprintf(st->arg, sizeof st->arg, "%s", line + used);
        st->arg[strcspn(st->arg, "\r\n")] = 0;
        nsteps++;
    }
    fclose(f);
    script_start = host_time_us();
}

/* false once the script says quit */
static bool run_script(void)
{
    double t = (host_time_us() - script_start) / 1e6;
    while (next_step < nsteps && steps[next_step].t <= t) {
        Step *st = &steps[next_step++];
        float x, y;
        if (!strcmp(st->action, "click") && sscanf(st->arg, "%f %f", &x, &y) == 2) {
            ui_click(x, y);
        } else if (!strcmp(st->action, "key")) {
            ui_press(SDL_GetKeyFromName(st->arg));
        } else if (!strcmp(st->action, "choose")) {
            snprintf(script_answer, sizeof script_answer, "%s", st->arg);
            answer_pending = true;
        } else if (!strcmp(st->action, "shot")) {
            ui_shot(st->arg);
        } else if (!strcmp(st->action, "quit")) {
            return false;
        }
    }
    return true;
}

/* ---- the game ---- */

static struct {
    SDL_Process *proc;
    SDL_IOStream *out;
    char line[1024];
    size_t len;
    char fatal_msg[1024];       /* the runtime's fatal error */
} child;

static void game_line(const char *s)
{
    if (!strncmp(s, "[fatal] ", 8) && !child.fatal_msg[0])
        snprintf(child.fatal_msg, sizeof child.fatal_msg, "%.1000s", s + 8);
}

static void read_game(void)
{
    char buf[4096];
    size_t n;
    while (child.out && (n = SDL_ReadIO(child.out, buf, sizeof buf)) > 0) {
        for (size_t i = 0; i < n; i++) {
            if (buf[i] == '\n' || buf[i] == '\r') {
                child.line[child.len] = 0;
                game_line(child.line);
                child.len = 0;
            } else if (child.len + 1 < sizeof child.line) {
                child.line[child.len++] = buf[i];
            }
        }
    }
}

static void start_game(void)
{
    /* the window's own options go along but its test script */
    const char *args[96];
    int n = 0;
    for (int i = 0; i < saved_argc && n < 84; i++) {
        if (!strcmp(saved_argv[i], "--script")) {
            i++;
            continue;
        }
        args[n++] = saved_argv[i];
    }
    args[n++] = "-g";
    args[n++] = game_path;
    args[n++] = "--gen";
    args[n++] = gen_path;
    args[n++] = "--launched";
    if (settings_get(SET_LOG, 0) == 1)
        args[n++] = "-v";
    args[n] = NULL;
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    child.proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!child.proc) {
        char text[256];
        snprintf(text, sizeof text, tr(T_GAME_CRASHED), -1);
        show_error(text, SDL_GetError());
        return;
    }
    rt_log("launcher: started the game");
    child.out = SDL_GetProcessOutput(child.proc);
    child.len = 0;
    child.fatal_msg[0] = 0;
    status[0] = 0;
    SDL_HideWindow(ui_window());
}

static void poll_game(void)
{
    if (!child.proc)
        return;
    read_game();
    int code = -1;
    if (!SDL_WaitProcess(child.proc, false, &code))
        return;
    read_game();
    if (child.len) {
        child.line[child.len] = 0;
        game_line(child.line);
        child.len = 0;
    }
    SDL_DestroyProcess(child.proc);
    child.proc = NULL;
    child.out = NULL;
    rt_log("launcher: the game ended with code %d", code);
    SDL_ShowWindow(ui_window());
    SDL_RaiseWindow(ui_window());
    if (child.fatal_msg[0]) {
        show_error(tr(T_GAME_FAILED), child.fatal_msg);
    } else if (code != 0) {
        char text[256];
        snprintf(text, sizeof text, tr(T_GAME_CRASHED), code);
        show_error(text, tr(T_SEE_LOG));
    }
}

static void play(void)
{
    if (module_translated(game_path, gen_path))
        start_game();
    else
        translate(true, PAGE_MAIN);
}

/* ---- the pages ---- */

static bool busy(void)
{
    return work.thread || dialog.open;
}

static void show_status(float x, float y, float w)
{
    if (status[0])
        ui_paragraph(FONT_BODY, x, y, w, UI_GOLD, status);
}

static void version_line(float x, float y)
{
    char v[200];
    snprintf(v, sizeof v, "ReSettlered IV %s - %s", rt_revision, SDL_GetPlatform());
    ui_gold(FONT_SMALL, x, y, v);
}

static void language_window(void)
{
    ui_dim();
    ui_block(false);
    float w = 340, h = 230, x = (UI_W - w) / 2, y0 = (UI_H - h) / 2;
    float y = ui_frame(x, y0, w, h, tr(T_LANGUAGE_TITLE)) + 4;
    static const struct {
        const char *name;
        int setting;
    } languages[] = {{"English", 0}, {"Deutsch", 1}};
    for (size_t i = 0; i < sizeof languages / sizeof languages[0]; i++, y += 42) {
        bool now = (texts == launcher_de) == (languages[i].setting == 1);
        char label[64];
        snprintf(label, sizeof label, now ? "> %s <" : "%s", languages[i].name);
        if (ui_button(x + 40, y, w - 80, 32, label, BUTTON_BRONZE)) {
            settings_set(SET_LANGUAGE, languages[i].setting);
            choose_language();
            language_open = false;
        }
    }
    if (ui_button(x + 40, y0 + h - 30 - 32, w - 80, 32, tr(T_BACK), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        language_open = false;
}

/* the first start's logo and name above its window */
static void header(void)
{
    ui_logo(46, 22, 104);
    ui_title(160, 30, "ReSettlered IV");
    ui_text(FONT_BODY, 166, 88, UI_MUTED, tr(T_SUBTITLE));
    if (ui_button(UI_W - 46 - 170, 40, 170, 30, tr(T_SET_LANGUAGE), BUTTON_BRONZE) && !busy())
        language_open = true;
}

#define WIN_X 60.f
#define WIN_Y 160.f
#define WIN_W 680.f
#define WIN_H 400.f
#define IN_X (WIN_X + 34)
#define IN_W (WIN_W - 68)
#define BTN_H 34.f
#define BTN_Y (WIN_Y + WIN_H - 34 - BTN_H)

static void page_welcome(bool *quit)
{
    header();
    float y = ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_WELCOME_TITLE));
    y += 8 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_WELCOME_TEXT));
    y += 14 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_WELCOME_FOLDER));
    bool b = busy();
    if ((ui_button(IN_X, BTN_Y, 180, BTN_H, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
        *quit = true;
    if ((ui_button(IN_X + IN_W - 280, BTN_Y, 280, BTN_H, tr(T_CHOOSE_FOLDER), BUTTON_BRONZE) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog();
}

static void page_translate(void)
{
    if (first_start)
        header();
    float y = first_start ? ui_frame(WIN_X, WIN_Y, WIN_W, WIN_H, tr(T_TRANSLATE_TITLE))
                          : ui_frame(110, 170, 580, 250, tr(T_TRANSLATE_TITLE));
    float x = first_start ? IN_X : 144, w = first_start ? IN_W : 512;
    y += 8 + ui_paragraph(FONT_BODY, x, y, w, UI_TEXT, tr(T_TRANSLATE_TEXT));
    ui_progress(x, y + 16, w, 26, -1);
}

/* The main page as the game's main menu: one panel, the title at the top
 * right, the column of buttons below it (the game's are 160 wide and 35
 * apart from y 135), the logo on the left where the game has its figures. */
#define COL_X 552.f
#define COL_Y 150.f
#define COL_W 170.f
#define COL_H 28.f
#define COL_STEP 38.f

static void page_main(bool *quit)
{
    ui_frame(20, 16, UI_W - 40, UI_H - 50, NULL);
    float tw = ui_title_width("ReSettlered IV");
    ui_title(UI_W - 48 - tw, 40, "ReSettlered IV");
    float sw = ui_text_width(FONT_BODY, tr(T_SUBTITLE));
    ui_text(FONT_BODY, UI_W - 52 - sw, 98, UI_MUTED, tr(T_SUBTITLE));
    ui_logo(70, 100, 330);
    bool b = busy();
    if ((ui_button(COL_X, COL_Y, COL_W, COL_H, tr(T_PLAY), BUTTON_BRONZE) || ui_key(SDLK_RETURN)) && !b)
        play();
    if (ui_button(COL_X, COL_Y + COL_STEP, COL_W, COL_H, tr(T_SETTINGS), BUTTON_BRONZE) && !b) {
        status[0] = 0;
        page = PAGE_SETTINGS;
    }
    if (ui_button(COL_X, COL_Y + 2 * COL_STEP, COL_W, COL_H, tr(T_PATCHES), BUTTON_BRONZE) && !b) {
        status[0] = 0;
        page = PAGE_PATCHES;
    }
    if (ui_button(COL_X, COL_Y + 3 * COL_STEP, COL_W, COL_H, tr(T_TOOLS), BUTTON_BRONZE) && !b) {
        status[0] = 0;
        page = PAGE_TOOLS;
    }
    if ((ui_button(COL_X, COL_Y + 8 * COL_STEP, COL_W, COL_H, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
        *quit = true;
    char line[1400];
    snprintf(line, sizeof line, tr(T_GAME_AT), game_path);
    ui_paragraph(FONT_SMALL, 56, 460, 440, UI_MUTED, line);
    show_status(COL_X - 20, COL_Y + 4 * COL_STEP + 10, COL_W + 40);
    version_line(28, UI_H - 26);
}

/* The pages below: a panel with the title on its plate, a text, a column of
 * buttons in the middle and Back at the foot. */
#define SUB_X 100.f
#define SUB_Y 56.f
#define SUB_W 600.f
#define SUB_H 500.f
#define SUB_BTN_X (SUB_X + 110)
#define SUB_BTN_W (SUB_W - 220)
#define SUB_STEP 40.f

static float sub_y;

static void sub_page(Text title, const char *text)
{
    float y = ui_frame(SUB_X, SUB_Y, SUB_W, SUB_H, tr(title));
    sub_y = y + 6 + ui_paragraph(FONT_BODY, SUB_X + 40, y, SUB_W - 80, UI_TEXT, text) + 14;
}

static bool sub_button(const char *label)
{
    bool hit = ui_button(SUB_BTN_X, sub_y, SUB_BTN_W, 30, label, BUTTON_BRONZE) && !busy();
    sub_y += SUB_STEP;
    return hit;
}

static void back_button(void)
{
    show_status(SUB_X + 40, SUB_Y + SUB_H - 110, SUB_W - 80);
    if ((ui_button(SUB_X + (SUB_W - 220) / 2, SUB_Y + SUB_H - 30 - 32, 220, 32, tr(T_BACK), BUTTON_RED) ||
         ui_key(SDLK_ESCAPE)) && !busy()) {
        status[0] = 0;
        page = PAGE_MAIN;
    }
}

static void page_settings(void)
{
    sub_page(T_SETTINGS, tr(T_SETTINGS_TEXT));
    char label[160];
    if (sub_button(tr(T_SET_LANGUAGE)))
        language_open = true;
    bool gpu = !patch_on(P_SOFTWARE_RENDER);
    snprintf(label, sizeof label, tr(T_SET_RENDERER), tr(gpu ? T_RENDER_GPU : T_RENDER_SOFTWARE));
    if (sub_button(label))
        settings_set(patch_defs[P_SOFTWARE_RENDER].key, gpu);
    int log = settings_get(SET_LOG, 0) == 1;
    snprintf(label, sizeof label, tr(T_SET_LOG), tr(log ? T_LOG_DETAILED : T_LOG_NORMAL));
    if (sub_button(label))
        settings_set(SET_LOG, !log);
    back_button();
}

/* The comfort patches of runtime/patchlist.h: a tick each with a line on
 * what it does; the technical ones are under Settings. */
static void page_patches(void)
{
    sub_page(T_PATCHES, tr(T_PATCHES_TEXT));
    float x = SUB_X + 50, w = SUB_W - 100, y = sub_y;
    ui_gold(FONT_PAGE, x, y, tr(T_GROUP_COMFORT));
    y += ui_line_height(FONT_PAGE) + 10;
    static const struct {
        PatchId id;
        Text name, hint;
    } list[] = {
        {P_DRAG_SCROLL, T_PATCH_DRAG_SCROLL, T_PATCH_DRAG_SCROLL_HINT},
        {P_DRAG_BOARD, T_PATCH_DRAG_BOARD, T_PATCH_DRAG_BOARD_HINT},
    };
    for (size_t i = 0; i < sizeof list / sizeof list[0]; i++) {
        bool on = patch_on(list[i].id);
        if (ui_checkbox(x, y, w, tr(list[i].name), &on) && !busy())
            settings_set(patch_defs[list[i].id].key, on);
        y += 26;
        y += 12 + ui_paragraph(FONT_SMALL, x + 30, y, w - 30, UI_MUTED, tr(list[i].hint));
    }
    back_button();
}

static void page_tools(void)
{
    sub_page(T_TOOLS, tr(T_TOOLS_TEXT));
    if (sub_button(tr(T_CHANGE_FOLDER)))
        open_dialog();
    if (sub_button(tr(T_RETRANSLATE)))
        translate(false, PAGE_TOOLS);
    char path[1400];
    if (sub_button(tr(T_OPEN_SAVES))) {
        snprintf(path, sizeof path, "%s/Save", data_dir);
        SDL_CreateDirectory(path);
        open_path(path);
    }
    if (sub_button(tr(T_OPEN_DATA)))
        open_path(data_dir);
    if (sub_button(tr(T_OPEN_LOG))) {
        snprintf(path, sizeof path, "%s/resettlered4.log", data_dir);
        open_path(path);
    }
    back_button();
}

/* the window that wants an OK, above whatever page is shown */
static void draw_modal(void)
{
    ui_dim();
    ui_block(false);
    float x = 120, w = UI_W - 2 * x, bh = 32;
    float h = 130 + bh + ui_paragraph_height(FONT_BODY, w - 70, modal.text) +
              (modal.detail[0] ? ui_paragraph_height(FONT_SMALL, w - 70, modal.detail) + 10 : 0);
    if (h > UI_H - 60)
        h = UI_H - 60;
    float y0 = (UI_H - h) / 2;
    float y = ui_frame(x, y0, w, h, tr(T_ERROR));
    y += 4 + ui_paragraph(FONT_BODY, x + 35, y, w - 70, UI_ERROR, modal.text);
    if (modal.detail[0])
        ui_paragraph(FONT_SMALL, x + 35, y + 6, w - 70, UI_TEXT, modal.detail);
    float by = y0 + h - 30 - bh;
    if (ui_button(x + 35, by, 200, bh, tr(T_OPEN_LOG_SHORT), BUTTON_BRONZE)) {
        char path[1200];
        snprintf(path, sizeof path, "%s/resettlered4.log", data_dir);
        open_path(path);
    }
    if (ui_button(x + w - 35 - 140, by, 140, bh, tr(T_OK), BUTTON_BRONZE) || ui_key(SDLK_RETURN) ||
        ui_key(SDLK_ESCAPE))
        modal.open = false;
}

int launcher_run(int argc, char **argv)
{
    saved_argc = argc;
    saved_argv = argv;
    if (!opt.user_dir)
        fatal("ReSettlered IV has no data folder: give --user-dir DIR");
    snprintf(data_dir, sizeof data_dir, "%s", opt.user_dir);
    snprintf(gen_path, sizeof gen_path, "%s/gen", data_dir);
    settings_load();
    choose_language();
    const char *g = settings_get_str(SET_GAME_DIR);
    if (g)
        snprintf(game_path, sizeof game_path, "%s", g);
    first_start = !g || !is_game(game_path);
    page = first_start ? PAGE_WELCOME : PAGE_MAIN;
    dialog.lock = SDL_CreateMutex();
    if (!ui_open("ReSettlered IV"))
        fatal("cannot open the launcher window: %s", SDL_GetError());
    rt_log("launcher: data folder %s, %s", data_dir, first_start ? "no game folder yet" : game_path);
    if (opt.script)
        load_script(opt.script);

    bool quit = false, again = false;
    while (!quit) {
        bool moving = work.thread || page == PAGE_TRANSLATE || opt.script;
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, child.proc ? 100 : again ? 0 : moving ? 16 : 500)) {
            do {
                if ((e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) && !child.proc)
                    quit = true;
                ui_event(&e);
            } while (SDL_PollEvent(&e));
        }
        if (opt.script && !run_script())
            quit = true;
        poll_dialog();
        poll_work();
        poll_game();
        if (child.proc)
            continue;           /* hidden while the game runs */
        ui_begin();
        ui_block(modal.open || language_open);
        switch (page) {
        case PAGE_WELCOME: page_welcome(&quit); break;
        case PAGE_TRANSLATE: page_translate(); break;
        case PAGE_MAIN: page_main(&quit); break;
        case PAGE_SETTINGS: page_settings(); break;
        case PAGE_PATCHES: page_patches(); break;
        case PAGE_TOOLS: page_tools(); break;
        }
        if (language_open && !modal.open)
            language_window();
        if (modal.open)
            draw_modal();
        again = ui_end();
    }
    /* only a test script quits while the game runs */
    if (child.proc)
        SDL_KillProcess(child.proc, false);
    if (work.thread)
        SDL_WaitThread(work.thread, NULL);
    ui_close();
    return 0;
}
