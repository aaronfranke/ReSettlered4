/* The game's file system: paths below GUEST_ROOT come from the user folder, which takes
 * every write, then the game folder, only ever read; names match without case everywhere. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "rt.h"

static char cwd[640] = GUEST_ROOT "\\Exe";

const char *vfs_cwd(void) { return cwd; }

/* rel below the root, with '/' separators, in the host's encoding, or NULL if
 * outside it */
static bool guest_rel(const char *path, char *rel, size_t n)
{
    char full[1024];
    int len;
    if (isalpha((unsigned char)path[0]) && path[1] == ':')
        len = snprintf(full, sizeof full, "%s", path);
    else if (path[0] == '\\' || path[0] == '/')
        len = snprintf(full, sizeof full, "C:%s", path);  /* the root's drive */
    else
        len = snprintf(full, sizeof full, "%s\\%s", cwd, path);
    /* a cut-off path would name another file */
    if (len < 0 || (size_t)len >= sizeof full)
        return false;
    size_t rl = strlen(GUEST_ROOT);
    if (strncasecmp(full, GUEST_ROOT, rl) || (full[rl] && full[rl] != '\\' && full[rl] != '/'))
        return false;
    /* split into parts, resolving "." and ".." */
    char *parts[64];
    int np = 0;
    char buf[1024], guest[600];
    snprintf(buf, sizeof buf, "%s", full + rl);
    for (char *save = NULL, *p = strtok_r(buf, "\\/", &save); p; p = strtok_r(NULL, "\\/", &save)) {
        if (!strcmp(p, "."))
            continue;
        if (!strcmp(p, "..")) {
            if (np)
                np--;
            continue;
        }
        if (np == 64)
            return false;
        parts[np++] = p;
    }
    size_t o = 0;
    guest[0] = 0;
    for (int i = 0; i < np; i++)
        o += (size_t)snprintf(guest + o, o < sizeof guest ? sizeof guest - o : 0, "%s%s", i ? "/" : "", parts[i]);
    if (o >= sizeof guest)
        return false;
    return s4r_guest_to_host(guest, rel, n) != (size_t)-1;
}

/* dir/rel with every part matched case-insensitively; parts that do not
 * exist are appended as given. Returns whether the whole path exists. */
static bool match_path(const char *dir, const char *rel, char *out, size_t n)
{
    snprintf(out, n, "%s", dir);
    /* the user folder may not exist yet: then not even the root is there */
    struct stat st;
    bool exists = !stat(dir, &st) && S_ISDIR(st.st_mode);
    char buf[600];
    snprintf(buf, sizeof buf, "%s", rel);
    for (char *save = NULL, *p = strtok_r(buf, "/", &save); p; p = strtok_r(NULL, "/", &save)) {
        const char *name = p;
        if (exists) {
            DIR *d = opendir(out);
            bool found = false;
            if (d) {
                for (struct dirent *e; (e = readdir(d));)
                    if (!strcasecmp(e->d_name, p)) {
                        size_t l = strlen(out);
                        snprintf(out + l, n - l, "/%s", e->d_name);
                        found = true;
                        break;
                    }
                closedir(d);
            }
            if (found)
                continue;
            exists = false;
        }
        size_t l = strlen(out);
        snprintf(out + l, n - l, "/%s", name);
    }
    return exists;
}

bool vfs_lookup(const char *guest, char *host, size_t n)
{
    char rel[1200];
    if (!guest_rel(guest, rel, sizeof rel))
        return false;
    if (opt.user_dir && strlen(opt.user_dir) + strlen(rel) + 1 < n &&
        match_path(opt.user_dir, rel, host, n))
        return true;
    return opt.game_dir && strlen(opt.game_dir) + strlen(rel) + 1 < n &&
           match_path(opt.game_dir, rel, host, n);
}

bool vfs_lookup_game(const char *guest, char *host, size_t n)
{
    char rel[1200];
    return guest_rel(guest, rel, sizeof rel) && opt.game_dir &&
           strlen(opt.game_dir) + strlen(rel) + 1 < n && match_path(opt.game_dir, rel, host, n);
}

static void make_dirs(char *path)
{
    for (char *p = path + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
#ifdef _WIN32
            mkdir(path);
#else
            mkdir(path, 0755);
#endif
            *p = '/';
        }
}

bool vfs_write_path(const char *guest, char *host, size_t n)
{
    char rel[1200];
    if (!opt.user_dir) {
        /* only a headless run without --user-dir gets here (main.c) */
        rt_log("cannot write %s: no user folder (--user-dir)", guest);
        return false;
    }
    if (!guest_rel(guest, rel, sizeof rel))
        return false;
    if (strlen(opt.user_dir) + strlen(rel) + 1 >= n) {
        rt_log("cannot write %s: the path is too long", guest);
        return false;
    }
    match_path(opt.user_dir, rel, host, n);
    make_dirs(host);
    return true;
}

/* FILE_ATTRIBUTE_* of a guest path, or 0xffffffff */
uint32_t vfs_attributes(const char *guest)
{
    char host[VFS_HOST_MAX];
    struct stat st;
    if (!vfs_lookup(guest, host, sizeof host) || stat(host, &st))
        return 0xffffffffu;
    return S_ISDIR(st.st_mode) ? 0x10 : 0x80;   /* DIRECTORY, NORMAL */
}

/* SetCurrentDirectory: only directories below the root exist */
bool vfs_chdir(const char *guest)
{
    char rel[1200], back[600];
    if (!guest_rel(guest, rel, sizeof rel) || vfs_attributes(guest) != 0x10 ||
        s4r_host_to_guest(rel, back, sizeof back) == (size_t)-1)
        return false;
    snprintf(cwd, sizeof cwd, "%s%s%s", GUEST_ROOT, back[0] ? "\\" : "", back);
    for (char *p = cwd; *p; p++)
        if (*p == '/')
            *p = '\\';
    return true;
}

/* DOS wildcards, case-insensitive; "*.*" matches names without a dot too */
static bool wild_match(const char *pat, const char *s)
{
    if (!strcmp(pat, "*.*"))
        return true;
    for (; *pat; pat++, s++) {
        if (*pat == '*') {
            for (const char *t = s;; t++) {
                if (wild_match(pat + 1, t))
                    return true;
                if (!*t)
                    return false;
            }
        }
        if (!*s)
            return false;
        if (*pat != '?' && tolower((unsigned char)*pat) != tolower((unsigned char)*s))
            return false;
    }
    return !*s;
}

static void list_into(const char *hostdir, const char *pat, char ***names, size_t *n)
{
    DIR *d = opendir(hostdir);
    if (!d)
        return;
    for (struct dirent *e; (e = readdir(d));) {
        char name[600];
        if (s4r_host_to_guest(e->d_name, name, sizeof name) == (size_t)-1 || !wild_match(pat, name))
            continue;
        bool dup = false;
        for (size_t i = 0; i < *n && !dup; i++)
            dup = !strcasecmp((*names)[i], name);
        if (dup)
            continue;
        *names = realloc(*names, (*n + 1) * sizeof **names);
        (*names)[(*n)++] = strdup(name);
    }
    closedir(d);
}

size_t vfs_find(const char *guest_pattern, char ***names, char *guest_dir, size_t dirn)
{
    *names = NULL;
    size_t n = 0;
    const char *slash = guest_pattern;
    for (const char *p = guest_pattern; *p; p++)
        if (*p == '\\' || *p == '/')
            slash = p + 1;
    const char *pat = slash;
    snprintf(guest_dir, dirn, "%.*s", (int)(slash - guest_pattern), guest_pattern);
    char rel[1200], host[VFS_HOST_MAX];
    const char *dir = guest_dir[0] ? guest_dir : ".";
    if (!guest_rel(dir, rel, sizeof rel))
        return 0;
    if (opt.user_dir && strlen(opt.user_dir) + strlen(rel) + 1 < sizeof host &&
        match_path(opt.user_dir, rel, host, sizeof host))
        list_into(host, pat, names, &n);
    if (opt.game_dir && strlen(opt.game_dir) + strlen(rel) + 1 < sizeof host &&
        match_path(opt.game_dir, rel, host, sizeof host))
        list_into(host, pat, names, &n);
    return n;
}

bool vfs_copy_up(const char *guest, char *host, size_t n)
{
    char src[VFS_HOST_MAX];
    if (!vfs_write_path(guest, host, n))
        return false;
    struct stat st;
    if (!stat(host, &st) || !vfs_lookup(guest, src, sizeof src) || !strcmp(src, host))
        return true;
    FILE *in = fopen(src, "rb"), *out = in ? fopen(host, "wb") : NULL;
    char buf[65536];
    size_t got;
    bool ok = in && out;
    while (ok && (got = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, got, out) != got)
            ok = false;
    if (in && ferror(in))
        ok = false;
    if (in)
        fclose(in);
    if (out && fclose(out) != 0)
        ok = false;
    if (!ok && out)
        remove(host);
    return ok;
}

bool vfs_mkdir(const char *guest)
{
    char host[VFS_HOST_MAX];
    if (!vfs_write_path(guest, host, sizeof host))
        return false;
#ifdef _WIN32
    if (!mkdir(host))
        return true;
#else
    if (!mkdir(host, 0755))
        return true;
#endif
    struct stat st;
    return errno == EEXIST && stat(host, &st) == 0 && S_ISDIR(st.st_mode);
}

/* only the user folder's copy can go: the game folder is never touched */
bool vfs_delete(const char *guest)
{
    char host[VFS_HOST_MAX];
    struct stat st;
    if (!vfs_write_path(guest, host, sizeof host) || stat(host, &st))
        return false;
    return !remove(host);
}
