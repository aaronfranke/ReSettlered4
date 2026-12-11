/* Runtime preferences: key=value lines in settings.ini in the user folder, read
 * once; --set key=value wins. Patch switches and the launcher's values live here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "mod.h"

#define MAX_KEYS 64

typedef struct {
    char key[32];
    char text[1024];
} Item;

static Item file_items[MAX_KEYS], cli_items[MAX_KEYS];
static int nfile, ncli;
static char path[1100];

static bool parse(const char *line, Item *out)
{
    const char *eq = strchr(line, '=');
    if (!eq || eq == line || eq - line >= (int)sizeof out->key)
        return false;
    size_t n = (size_t)(eq - line);
    while (n && (line[n - 1] == ' ' || line[n - 1] == '\t'))
        n--;
    memcpy(out->key, line, n);
    out->key[n] = 0;
    snprintf(out->text, sizeof out->text, "%s", eq + 1);
    out->text[strcspn(out->text, "\r\n")] = 0;
    return true;
}

static bool number(const char *s, int *v)
{
    char *end;
    long x = strtol(s, &end, 10);
    if (end == s)
        return false;
    *v = (int)x;
    return true;
}

/* --set key=value */
void settings_override(const char *arg)
{
    int v;
    if (ncli == MAX_KEYS || !parse(arg, &cli_items[ncli]) || !number(cli_items[ncli].text, &v))
        fatal("--set %s: expected key=number", arg);
    ncli++;
}

void settings_load(void)
{
    if (!opt.user_dir)
        return;
    char line[1100];
    snprintf(path, sizeof path, "%s/settings.ini", opt.user_dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    nfile = 0;
    while (nfile < MAX_KEYS && fgets(line, sizeof line, f))
        if (line[0] != '#' && line[0] != ';' && parse(line, &file_items[nfile]))
            nfile++;
    fclose(f);
}

static const char *lookup(const char *key)
{
    for (int i = ncli - 1; i >= 0; i--)
        if (!strcmp(cli_items[i].key, key))
            return cli_items[i].text;
    for (int i = 0; i < nfile; i++)
        if (!strcmp(file_items[i].key, key))
            return file_items[i].text;
    return NULL;
}

int settings_get(const char *key, int fallback)
{
    const char *t = lookup(key);
    int v;
    return t && number(t, &v) ? v : fallback;
}

const char *settings_get_str(const char *key)
{
    return lookup(key);
}

/* rewritten whole: one value per click, and the game never writes this file */
void settings_set_str(const char *key, const char *text)
{
    int i = 0;
    while (i < nfile && strcmp(file_items[i].key, key))
        i++;
    if (i == nfile) {
        if (nfile == MAX_KEYS) {
            rt_log("settings: no room for %s", key);
            return;
        }
        snprintf(file_items[nfile++].key, sizeof file_items[0].key, "%s", key);
    }
    snprintf(file_items[i].text, sizeof file_items[i].text, "%s", text);
    /* a value set now beats an older --set for the rest of the run */
    for (int k = 0; k < ncli; k++)
        if (!strcmp(cli_items[k].key, key))
            snprintf(cli_items[k].text, sizeof cli_items[k].text, "%s", text);
    if (!path[0] && opt.user_dir)
        snprintf(path, sizeof path, "%s/settings.ini", opt.user_dir);
    if (!path[0]) {
        rt_log("settings: cannot write settings.ini (no user folder)");
        return;
    }
    char tmp[1200];
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        rt_log("settings: cannot write %s", tmp);
        return;
    }
    bool ok = true;
    for (int k = 0; k < nfile; k++)
        if (fprintf(f, "%s=%s\n", file_items[k].key, file_items[k].text) < 0)
            ok = false;
    if (fclose(f) != 0)
        ok = false;
    if (!ok || !SDL_RenamePath(tmp, path)) {
        if (ok)
            rt_log("settings: cannot replace %s: %s", path, SDL_GetError());
        else
            rt_log("settings: cannot write %s", tmp);
        SDL_RemovePath(tmp);
    }
}

void settings_set(const char *key, int value)
{
    char t[16];
    snprintf(t, sizeof t, "%d", value);
    settings_set_str(key, t);
}
