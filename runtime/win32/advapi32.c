/* ADVAPI32: the registry and the user name.
 *
 * The registry lives in memory, seeded with what the GOG installer writes
 * (docs/game-notes.md), with Path pointing at the game's guest root.
 * Keys the game creates or values it sets last until it exits. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "rt.h"

#define HKEY_CLASSES_ROOT 0x80000000u
#define HKEY_CURRENT_USER 0x80000001u
#define HKEY_LOCAL_MACHINE 0x80000002u
#define HKEY_USERS 0x80000003u

#define REG_SZ 1
#define REG_DWORD 4

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_INVALID_HANDLE 6
#define ERROR_MORE_DATA 234

typedef struct {
    char *key;                  /* full path, e.g. "HKLM\Software\BlueByte\Settlers4" */
    char *name;                 /* "" for the default value */
    uint32_t type;
    uint8_t *data;
    uint32_t size;
} RegValue;

static RegValue *values;
static size_t nvalues;
static char **keys;             /* keys that exist, values or not */
static size_t nkeys;

static void add_key(const char *key)
{
    for (size_t i = 0; i < nkeys; i++)
        if (!strcasecmp(keys[i], key))
            return;
    keys = realloc(keys, (nkeys + 1) * sizeof *keys);
    keys[nkeys++] = strdup(key);
    /* the parents exist too */
    char *parent = strdup(key), *slash = strrchr(parent, '\\');
    if (slash) {
        *slash = 0;
        add_key(parent);
    }
    free(parent);
}

static bool key_exists(const char *key)
{
    for (size_t i = 0; i < nkeys; i++)
        if (!strcasecmp(keys[i], key))
            return true;
    return false;
}

static RegValue *find_value(const char *key, const char *name)
{
    for (size_t i = 0; i < nvalues; i++)
        if (!strcasecmp(values[i].key, key) && !strcasecmp(values[i].name, name))
            return &values[i];
    return NULL;
}

static void set_value(const char *key, const char *name, uint32_t type, const void *data, uint32_t size)
{
    add_key(key);
    RegValue *v = find_value(key, name);
    if (!v) {
        values = realloc(values, (nvalues + 1) * sizeof *values);
        v = &values[nvalues++];
        v->key = strdup(key);
        v->name = strdup(name);
        v->data = NULL;
    }
    free(v->data);
    v->type = type;
    v->data = malloc(size ? size : 1);
    memcpy(v->data, data, size);
    v->size = size;
}

static void set_dword(const char *key, const char *name, uint32_t d)
{
    uint8_t b[4] = {(uint8_t)d, (uint8_t)(d >> 8), (uint8_t)(d >> 16), (uint8_t)(d >> 24)};
    set_value(key, name, REG_DWORD, b, 4);
}

static void set_string(const char *key, const char *name, const char *s)
{
    set_value(key, name, REG_SZ, s, (uint32_t)strlen(s) + 1);
}

static void seed(void)
{
    static bool done;
    if (done)
        return;
    done = true;
    const char *s4 = "HKLM\\Software\\BlueByte\\Settlers4";
    set_dword(s4, "Language", 0);
    set_dword(s4, "Version", 1516);
    set_string(s4, "Program", "exe\\s4_main.exe");
    set_string(s4, "Path", GUEST_ROOT);
    set_dword("HKLM\\Software\\BlueByte\\Settlers4\\Extra1", "CDVersion", 901);
    set_dword("HKLM\\Software\\BlueByte\\Settlers4\\Extra2", "CDVersion", 1090);
}

/* ---- open keys ---- */

#define KEY_HANDLE_BASE 0x00002000u
#define MAX_KEYS 256
static char *open_keys[MAX_KEYS];

static const char *key_path(uint32_t h)
{
    switch (h) {
    case HKEY_CLASSES_ROOT: return "HKCR";
    case HKEY_CURRENT_USER: return "HKCU";
    case HKEY_LOCAL_MACHINE: return "HKLM";
    case HKEY_USERS: return "HKU";
    }
    uint32_t i = (h - KEY_HANDLE_BASE) / 4;
    if (h < KEY_HANDLE_BASE || (h - KEY_HANDLE_BASE) % 4 || i >= MAX_KEYS)
        return NULL;
    return open_keys[i];
}

/* parent\sub without leading, trailing or doubled backslashes */
static void join(char *out, size_t n, const char *parent, const char *sub)
{
    snprintf(out, n, "%s", parent);
    size_t o = strlen(out);
    bool sep = false;
    for (const char *p = sub ? sub : ""; *p && o + 2 < n; p++) {
        if (*p == '\\') {
            sep = true;
            continue;
        }
        if (sep || p == sub) {
            out[o++] = '\\';
            sep = false;
        }
        out[o++] = *p;
    }
    out[o] = 0;
}

static uint32_t open_key(const char *path)
{
    for (uint32_t i = 0; i < MAX_KEYS; i++)
        if (!open_keys[i]) {
            open_keys[i] = strdup(path);
            return KEY_HANDLE_BASE + 4 * i;
        }
    fatal("more than %d open registry keys", MAX_KEYS);
}

static void a_RegOpenKeyExA(void)
{
    seed();
    uint32_t parent = ARG(0), sub = ARG(1), out = ARG(4);
    const char *pp = key_path(parent);
    if (!pp) {
        RET_STD(5, ERROR_INVALID_HANDLE);
        return;
    }
    char path[512];
    join(path, sizeof path, pp, sub ? gstr(sub) : NULL);
    bool ok = key_exists(path) || !strchr(path, '\\');
    LOGV("RegOpenKeyExA(\"%s\") = %s", path, ok ? "ok" : "not found");
    if (!ok) {
        RET_STD(5, ERROR_FILE_NOT_FOUND);
        return;
    }
    WD(out, open_key(path));
    RET_STD(5, 0);
}

static void a_RegCreateKeyExA(void)
{
    seed();
    uint32_t parent = ARG(0), sub = ARG(1), out = ARG(7), disp = ARG(8);
    const char *pp = key_path(parent);
    if (!pp) {
        RET_STD(9, ERROR_INVALID_HANDLE);
        return;
    }
    char path[512];
    join(path, sizeof path, pp, sub ? gstr(sub) : NULL);
    bool existed = key_exists(path);
    add_key(path);
    LOGV("RegCreateKeyExA(\"%s\") %s", path, existed ? "opened" : "created");
    WD(out, open_key(path));
    if (disp)
        WD(disp, existed ? 2 : 1);  /* REG_OPENED_EXISTING_KEY, REG_CREATED_NEW_KEY */
    RET_STD(9, 0);
}

static void a_RegCloseKey(void)
{
    uint32_t h = ARG(0), i = (h - KEY_HANDLE_BASE) / 4;
    if (h >= KEY_HANDLE_BASE && i < MAX_KEYS && open_keys[i]) {
        free(open_keys[i]);
        open_keys[i] = NULL;
    }
    RET_STD(1, 0);
}

static void a_RegQueryValueExA(void)
{
    uint32_t h = ARG(0), name = ARG(1), type = ARG(3), data = ARG(4), cb = ARG(5);
    const char *path = key_path(h);
    if (!path) {
        RET_STD(6, ERROR_INVALID_HANDLE);
        return;
    }
    const char *n = name ? gstr(name) : "";
    RegValue *v = find_value(path, n);
    LOGV("RegQueryValueExA(\"%s\", \"%s\") = %s", path, n, v ? "found" : "not found");
    if (!v) {
        RET_STD(6, ERROR_FILE_NOT_FOUND);
        return;
    }
    if (type)
        WD(type, v->type);
    uint32_t room = cb ? RD(cb) : 0;
    if (cb)
        WD(cb, v->size);
    if (!data) {
        RET_STD(6, 0);
        return;
    }
    if (room < v->size) {
        RET_STD(6, ERROR_MORE_DATA);
        return;
    }
    memcpy(MEM + data, v->data, v->size);
    RET_STD(6, 0);
}

static void a_RegSetValueExA(void)
{
    uint32_t h = ARG(0), name = ARG(1), type = ARG(3), data = ARG(4), cb = ARG(5);
    const char *path = key_path(h);
    if (!path) {
        RET_STD(6, ERROR_INVALID_HANDLE);
        return;
    }
    const char *n = name ? gstr(name) : "";
    LOGV("RegSetValueExA(\"%s\", \"%s\", type %u, %u bytes)", path, n, type, cb);
    set_value(path, n, type, MEM + data, cb);
    RET_STD(6, 0);
}

static void a_GetUserNameA(void)
{
    /* a fixed name: the host's user name is none of the game's business */
    static const char name[] = "Player";
    uint32_t buf = ARG(0), size = ARG(1);
    uint32_t room = RD(size);
    WD(size, sizeof name);
    if (room < sizeof name) {
        win_set_last_error(122);    /* ERROR_INSUFFICIENT_BUFFER */
        RET_STD(2, 0);
        return;
    }
    gstrcpy(buf, name);
    RET_STD(2, 1);
}

const NativeExport advapi32_exports[] = {
    {"advapi32", "RegOpenKeyExA", a_RegOpenKeyExA},
    {"advapi32", "RegCreateKeyExA", a_RegCreateKeyExA},
    {"advapi32", "RegCloseKey", a_RegCloseKey},
    {"advapi32", "RegQueryValueExA", a_RegQueryValueExA},
    {"advapi32", "RegSetValueExA", a_RegSetValueExA},
    {"advapi32", "GetUserNameA", a_GetUserNameA},
    {NULL, NULL, NULL},
};
