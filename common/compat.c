/* Path wrappers so the recompiler and the runtime can open and list the UTF-8 paths
 * SDL gives them on Windows (compat.h). */
#include "compat.h"

#if defined(_WIN32)
/* The wrappers below replace these before the real functions are called. */
#undef fopen
#undef stat
#undef mkdir
#undef remove
#undef rename

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

bool s4r_win9x(void)
{
    static int family;
    if (!family) {
        /* by name: newer SDKs mark GetVersion deprecated, yet it is the one that tells 9x */
        typedef DWORD (WINAPI *GetVersionFn)(void);
        GetVersionFn get = (GetVersionFn)(void (*)(void))GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                                       "GetVersion");
        family = get && (get() & 0x80000000u) ? 2 : 1;
    }
    return family == 2;
}

/* UTF-8 is converted by hand: Windows 95 has no CP_UTF8, and NT 4 no MB_ERR_INVALID_CHARS
 * for it. out takes one character per byte; false when s is not UTF-8. */
static bool utf8_to_wide(const char *s, wchar_t *out)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned c;
    do {
        c = *p++;
        int more = c < 0x80 ? 0 : c < 0xc2 ? -1 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : c < 0xf5 ? 3 : -1;
        if (more < 0) {
            return false;
        }
        if (more) {
            c &= 0x3fu >> more;
        }
        for (; more; more--, p++) {
            if ((*p & 0xc0) != 0x80) {
                return false;
            }
            c = c << 6 | (*p & 0x3f);
        }
        if (c > 0xffff) {
            *out++ = (wchar_t)(0xd800 | (c - 0x10000) >> 10);
            c = 0xdc00 | (c & 0x3ff);
        }
        *out++ = (wchar_t)c;
    } while (c);
    return true;
}

/* the length of the UTF-8 written to out, (size_t)-1 when it does not fit */
static size_t wide_to_utf8(const wchar_t *w, char *out, size_t n)
{
    size_t len = 0;
    for (;; w++) {
        unsigned c = *w;
        if (c >= 0xd800 && c < 0xdc00 && w[1] >= 0xdc00 && w[1] < 0xe000) {
            c = 0x10000 + ((c & 0x3ff) << 10) + (*++w & 0x3ff);
        }
        int more = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        if (n - len <= (size_t)more) {
            return (size_t)-1;
        }
        out[len++] = (char)(more ? (0xff00u >> (more + 1) & 0xff) | c >> 6 * more : c);
        while (more) {
            out[len++] = (char)(0x80 | (c >> 6 * --more & 0x3f));
        }
        if (!c) {
            return len - 1;
        }
    }
}

/* one code page's bytes as wide characters, NULL when they are not valid there */
static wchar_t *wide_in(const char *path, UINT cp)
{
    if (!path) {
        return NULL;
    }
    /* no code page makes more wide characters than it has bytes */
    size_t n = strlen(path) + 1;
    wchar_t *w = malloc(n * sizeof *w);
    if (w && !(cp == CP_UTF8 ? utf8_to_wide(path, w) : MultiByteToWideChar(cp, 0, path, -1, w, (int)n) > 0)) {
        free(w);
        return NULL;
    }
    return w;
}

struct S4R_DIR {
    HANDLE find;
    WIN32_FIND_DATAW data;
    bool first;
    struct dirent entry;
};

static HANDLE find_first(const char *pattern, WIN32_FIND_DATAW *data)
{
    HANDLE find = INVALID_HANDLE_VALUE;
    if (s4r_win9x()) {
        WIN32_FIND_DATAA found;
        char *a = s4r_ansi(pattern);
        if (a) {
            find = FindFirstFileA(a, &found);
        }
        if (find != INVALID_HANDLE_VALUE) {
            MultiByteToWideChar(CP_ACP, 0, found.cFileName, -1, data->cFileName, MAX_PATH);
        }
        free(a);
        return find;
    }
    wchar_t *w = s4r_wide_path(pattern);
    if (w) {
        find = FindFirstFileW(w, data);
    }
    free(w);
    return find;
}

static bool find_next(HANDLE find, WIN32_FIND_DATAW *data)
{
    if (s4r_win9x()) {
        WIN32_FIND_DATAA found;
        return FindNextFileA(find, &found)
            && MultiByteToWideChar(CP_ACP, 0, found.cFileName, -1, data->cFileName, MAX_PATH);
    }
    return FindNextFileW(find, data);
}

DIR *s4r_opendir(const char *path)
{
    size_t size = strlen(path) + sizeof "/*";
    char *pattern = malloc(size);
    DIR *dir = malloc(sizeof *dir);
    if (dir) {
        dir->find = INVALID_HANDLE_VALUE;
        dir->first = true;
    }
    if (pattern && dir && *path) {
        snprintf(pattern, size, "%s/*", path);
        dir->find = find_first(pattern, &dir->data);
    }
    if (dir && dir->find == INVALID_HANDLE_VALUE) {
        free(dir);
        dir = NULL;
    }
    if (!dir) {
        errno = ENOENT;
    }
    free(pattern);
    return dir;
}

struct dirent *s4r_readdir(DIR *dir)
{
    if (!dir->first && !find_next(dir->find, &dir->data)) {
        return NULL;
    }
    dir->first = false;
    wide_to_utf8(dir->data.cFileName, dir->entry.d_name, sizeof dir->entry.d_name);
    return &dir->entry;
}

int s4r_closedir(DIR *dir)
{
    int result = FindClose(dir->find) ? 0 : -1;
    free(dir);
    return result;
}

wchar_t *s4r_wide_path(const char *path)
{
    wchar_t *w = wide_in(path, CP_UTF8);
    return w ? w : wide_in(path, CP_ACP);
}

char *s4r_utf8(const char *path)
{
    wchar_t *w = s4r_wide_path(path);
    size_t n = w ? 3 * wcslen(w) + 1 : 0;
    char *s = n ? malloc(n) : NULL;
    if (s) {
        wide_to_utf8(w, s, n);
    }
    free(w);
    return s;
}

char *s4r_ansi(const char *path)
{
    wchar_t *w = s4r_wide_path(path);
    int n = w ? WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL) : 0;
    char *a = n > 0 ? malloc((size_t)n) : NULL;
    BOOL lost = FALSE;
    if (a && (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, &lost) || lost)) {
        free(a);
        a = NULL;
    }
    free(w);
    if (!a) {
        errno = ENOENT;
    }
    return a;
}

FILE *s4r_fopen(const char *path, const char *mode)
{
    if (s4r_win9x()) {
        char *a = s4r_ansi(path);
        FILE *f = a ? fopen(a, mode) : NULL;
        free(a);
        return f;
    }
    wchar_t *w = s4r_wide_path(path), *m = wide_in(mode, CP_UTF8);
    FILE *f = w && m ? _wfopen(w, m) : NULL;
    if (!w || !m)
        errno = ENOENT;
    free(w);
    free(m);
    return f;
}

int s4r_stat(const char *path, struct stat *st)
{
    if (s4r_win9x()) {
        char *a = s4r_ansi(path);
        int r = a ? stat(a, st) : -1;
        free(a);
        return r;
    }
    wchar_t *w = s4r_wide_path(path);
    if (!w) {
        errno = ENOENT;
        return -1;
    }
    /* MSVCRT on Windows 7 and older finds no folder with a slash at its end */
    size_t n = wcslen(w);
    if (n > 1 && (w[n - 1] == '/' || w[n - 1] == '\\') && w[n - 2] != ':') {
        w[n - 1] = 0;
    }
    struct _stat64 ws;
    int r = _wstat64(w, &ws);
    free(w);
    if (r == 0 && st) {
        memset(st, 0, sizeof *st);
        st->st_mode = ws.st_mode;
        st->st_size = ws.st_size;
        st->st_mtime = ws.st_mtime;
    }
    return r;
}

int s4r_mkdir(const char *path)
{
    if (s4r_win9x()) {
        char *a = s4r_ansi(path);
        int r = a ? _mkdir(a) : -1;
        free(a);
        return r;
    }
    wchar_t *w = s4r_wide_path(path);
    int r = w ? _wmkdir(w) : -1;
    if (!w)
        errno = ENOENT;
    free(w);
    return r;
}

int s4r_remove(const char *path)
{
    if (s4r_win9x()) {
        char *a = s4r_ansi(path);
        int r = a ? remove(a) : -1;
        free(a);
        return r;
    }
    wchar_t *w = s4r_wide_path(path);
    int r = w ? _wremove(w) : -1;
    if (!w)
        errno = ENOENT;
    free(w);
    return r;
}

int s4r_rename(const char *oldpath, const char *newpath)
{
    if (s4r_win9x()) {
        char *a = s4r_ansi(oldpath), *b = s4r_ansi(newpath);
        int r = a && b ? rename(a, b) : -1;
        free(a);
        free(b);
        return r;
    }
    wchar_t *a = s4r_wide_path(oldpath), *b = s4r_wide_path(newpath);
    int r = a && b ? _wrename(a, b) : -1;
    if (!a || !b)
        errno = ENOENT;
    free(a);
    free(b);
    return r;
}

/* Windows-1252, the code page of everything the game types and writes. */
static size_t convert(UINT from, UINT to, const char *in, char *out, size_t n)
{
    if (!in || !out || !n)
        return (size_t)-1;
    wchar_t *wide = wide_in(in, from);
    size_t len = (size_t)-1;
    if (wide && to == CP_UTF8) {
        len = wide_to_utf8(wide, out, n);
    } else if (wide) {
        int m = WideCharToMultiByte(to, 0, wide, -1, out, (int)n, NULL, NULL);
        if (m > 0) {
            len = (size_t)m - 1;
        }
    }
    free(wide);
    return len;
}

size_t s4r_guest_to_host(const char *in, char *out, size_t n) { return convert(1252, CP_UTF8, in, out, n); }

size_t s4r_host_to_guest(const char *in, char *out, size_t n) { return convert(CP_UTF8, 1252, in, out, n); }

#else /* the other systems open the game's bytes as they are */

size_t s4r_guest_to_host(const char *in, char *out, size_t n)
{
    if (!in || !out || !n)
        return (size_t)-1;
    size_t len = strlen(in);
    if (len >= n)
        return (size_t)-1;
    memcpy(out, in, len + 1);
    return len;
}

size_t s4r_host_to_guest(const char *in, char *out, size_t n) { return s4r_guest_to_host(in, out, n); }

#endif
