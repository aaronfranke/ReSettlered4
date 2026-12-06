/* The game's language (docs/game-notes.md, Language).
 *
 * S4_Main reloads its texts with the Language value of
 * Config\MiscData1.cfg (0x4ec0d0), which also picks GuiEngine2's charset
 * and the logo. With game_language set, the user folder gets a copy of the
 * game's file with that value, which the game then reads in place of its
 * own; unset again, the copy goes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "patchlist.h"

#define MISCDATA GUEST_ROOT "\\Config\\MiscData1.cfg"
#define KEY "Language"

static size_t read_all(const char *path, char *buf, size_t n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    size_t len = fread(buf, 1, n - 1, f);
    fclose(f);
    buf[len] = 0;
    return len;
}

/* text with the number after "Language =" set to value; false without that line */
static bool with_language(const char *text, int value, char *out, size_t n)
{
    const char *key = strstr(text, KEY);
    if (!key)
        return false;
    const char *p = key + strlen(KEY);
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p++ != '=')
        return false;
    while (*p == ' ' || *p == '\t')
        p++;
    const char *end = p;
    while (*end >= '0' && *end <= '9')
        end++;
    if (end == p)
        return false;
    int len = snprintf(out, n, "%.*s%d%s", (int)(p - text), text, value, end);
    return len > 0 && (size_t)len < n;
}

static int language_in(const char *text)
{
    const char *key = strstr(text, KEY);
    const char *eq = key ? strchr(key, '=') : NULL;
    return eq ? atoi(eq + 1) : -1;
}

static void choose_language(void)
{
    int lang = settings_get(SET_GAME_LANGUAGE, -1);
    char game_path[1200], user_path[1200], game[4096], user[4096], made[4200];
    if (!vfs_lookup_game(MISCDATA, game_path, sizeof game_path) || !read_all(game_path, game, sizeof game)) {
        if (lang >= 0)
            rt_log("game_language: the copy has no Config/MiscData1.cfg; its language stays");
        return;
    }
    bool have_user = vfs_lookup(MISCDATA, user_path, sizeof user_path) && strcmp(user_path, game_path) &&
                     read_all(user_path, user, sizeof user);
    if (lang < 0) {
        /* only a copy this patch made goes: the game's file with another value */
        if (have_user && with_language(game, language_in(user), made, sizeof made) && !strcmp(made, user))
            vfs_delete(MISCDATA);
        return;
    }
    if (!with_language(game, lang, made, sizeof made)) {
        rt_log("game_language: Config/MiscData1.cfg has no Language line; its language stays");
        return;
    }
    rt_log("game language %d", lang);
    if (have_user && !strcmp(made, user))
        return;
    FILE *f = vfs_write_path(MISCDATA, user_path, sizeof user_path) ? fopen(user_path, "wb") : NULL;
    if (!f || fwrite(made, 1, strlen(made), f) != strlen(made))
        rt_log("game_language: cannot write %s", user_path);
    if (f)
        fclose(f);
}

MOD("game_language", choose_language);
