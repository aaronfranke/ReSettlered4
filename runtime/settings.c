/* Preferences of the runtime (not of the game): key=value lines in
 * settings.ini in the user folder, read once at start. --set key=value on
 * the command line wins over the file, for tests and quick tries. The
 * patches read their switches here (patchlist.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mod.h"

#define MAX_KEYS 64

typedef struct {
    char key[32];
    int value;
} Item;

static Item file_items[MAX_KEYS], cli_items[MAX_KEYS];
static int nfile, ncli;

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
    char *end;
    out->value = (int)strtol(eq + 1, &end, 10);
    return end != eq + 1;
}

/* --set key=value */
void settings_override(const char *arg)
{
    if (ncli == MAX_KEYS || !parse(arg, &cli_items[ncli]))
        fatal("--set %s: expected key=number", arg);
    ncli++;
}

void settings_load(void)
{
    if (!opt.user_dir)
        return;
    char path[1024], line[256];
    snprintf(path, sizeof path, "%s/settings.ini", opt.user_dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    while (nfile < MAX_KEYS && fgets(line, sizeof line, f))
        if (line[0] != '#' && line[0] != ';' && parse(line, &file_items[nfile]))
            nfile++;
    fclose(f);
}

int settings_get(const char *key, int fallback)
{
    for (int i = ncli - 1; i >= 0; i--)
        if (!strcmp(cli_items[i].key, key))
            return cli_items[i].value;
    for (int i = 0; i < nfile; i++)
        if (!strcmp(file_items[i].key, key))
            return file_items[i].value;
    return fallback;
}
