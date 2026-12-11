/* opendir, readdir and closedir for Microsoft's C library, and path wrappers so the
 * recompiler and the runtime can open the UTF-8 paths SDL gives them (compat.h). */
#include "compat.h"

#if defined(_WIN32)
/* The wrappers below replace these before the real functions are called. */
#undef fopen
#undef stat
#undef mkdir
#undef remove
#undef rename
#undef opendir

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <errno.h>
#include <io.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if !defined(__MINGW32__)
struct S4R_DIR {
    intptr_t handle;
    struct _finddata_t data;
    bool first;
    struct dirent entry;
};

DIR *opendir(const char *path)
{
    if (!*path) {
        errno = ENOENT;
        return NULL;
    }
    size_t size = strlen(path) + sizeof "/*";
    char *pattern = malloc(size);
    DIR *dir = malloc(sizeof *dir);
    if (pattern && dir) {
        snprintf(pattern, size, "%s/*", path);
        dir->handle = _findfirst(pattern, &dir->data);
        dir->first = true;
    }
    if (!pattern || !dir || dir->handle == -1) {
        free(dir);
        dir = NULL;
    }
    free(pattern);
    return dir;
}

struct dirent *readdir(DIR *dir)
{
    if (!dir->first && _findnext(dir->handle, &dir->data)) {
        return NULL;
    }
    dir->first = false;
    strcpy(dir->entry.d_name, dir->data.name);
    return &dir->entry;
}

int closedir(DIR *dir)
{
    int result = _findclose(dir->handle);
    free(dir);
    return result;
}
#endif

/* one code page's bytes as wide characters, NULL when they are not valid there */
static wchar_t *wide_in(const char *path, UINT cp)
{
    if (!path)
        return NULL;
    DWORD flags = cp == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0;
    int n = MultiByteToWideChar(cp, flags, path, -1, NULL, 0);
    wchar_t *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
    if (w && !MultiByteToWideChar(cp, flags, path, -1, w, n)) {
        free(w);
        return NULL;
    }
    return w;
}

wchar_t *s4r_wide_path(const char *path)
{
    wchar_t *w = wide_in(path, CP_UTF8);
    return w ? w : wide_in(path, CP_ACP);
}

FILE *s4r_fopen(const char *path, const char *mode)
{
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
    wchar_t *w = s4r_wide_path(path);
    if (!w) {
        errno = ENOENT;
        return -1;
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
    wchar_t *w = s4r_wide_path(path);
    int r = w ? _wmkdir(w) : -1;
    if (!w)
        errno = ENOENT;
    free(w);
    return r;
}

int s4r_remove(const char *path)
{
    wchar_t *w = s4r_wide_path(path);
    int r = w ? _wremove(w) : -1;
    if (!w)
        errno = ENOENT;
    free(w);
    return r;
}

int s4r_rename(const char *oldpath, const char *newpath)
{
    wchar_t *a = s4r_wide_path(oldpath), *b = s4r_wide_path(newpath);
    int r = a && b ? _wrename(a, b) : -1;
    if (!a || !b)
        errno = ENOENT;
    free(a);
    free(b);
    return r;
}

/* A short (8.3) path is ASCII, so the ANSI opendir can read a folder whose real path
 * is UTF-8 or outside the ANSI code page. */
static char *short_path(const char *path)
{
    wchar_t *w = s4r_wide_path(path);
    if (!w)
        return NULL;
    DWORD n = GetShortPathNameW(w, NULL, 0);
    wchar_t *s = n ? malloc((size_t)n * sizeof *s) : NULL;
    if (s && !GetShortPathNameW(w, s, n)) {
        free(s);
        s = NULL;
    }
    free(w);
    if (!s)
        return NULL;
    int m = WideCharToMultiByte(CP_ACP, 0, s, -1, NULL, 0, NULL, NULL);
    char *a = m > 0 ? malloc((size_t)m) : NULL;
    if (a)
        WideCharToMultiByte(CP_ACP, 0, s, -1, a, m, NULL, NULL);
    free(s);
    return a;
}

DIR *s4r_opendir(const char *path)
{
    char *ansi = short_path(path);
    DIR *d = ansi ? opendir(ansi) : NULL;
    free(ansi);
    return d;
}

/* Windows-1252, the code page of everything the game types and writes. */
static size_t convert(UINT from, UINT to, const char *in, char *out, size_t n)
{
    if (!in || !out || !n)
        return (size_t)-1;
    int w = MultiByteToWideChar(from, 0, in, -1, NULL, 0);
    wchar_t *wide = w > 0 ? malloc((size_t)w * sizeof *wide) : NULL;
    size_t len = (size_t)-1;
    if (wide && MultiByteToWideChar(from, 0, in, -1, wide, w)) {
        int m = WideCharToMultiByte(to, 0, wide, -1, NULL, 0, NULL, NULL);
        if (m > 0 && (size_t)m <= n && WideCharToMultiByte(to, 0, wide, -1, out, m, NULL, NULL))
            len = (size_t)m - 1;
    }
    free(wide);
    return len;
}

bool s4r_paths_utf8(void) { return GetACP() == CP_UTF8; }

static size_t copy_path(const char *in, char *out, size_t n)
{
    if (!in || !out || !n)
        return (size_t)-1;
    size_t len = strlen(in);
    if (len >= n)
        return (size_t)-1;
    memcpy(out, in, len + 1);
    return len;
}

size_t s4r_guest_to_host(const char *in, char *out, size_t n)
{
    if (!s4r_paths_utf8())
        return copy_path(in, out, n);
    return convert(1252, CP_UTF8, in, out, n);
}

size_t s4r_host_to_guest(const char *in, char *out, size_t n)
{
    if (!s4r_paths_utf8())
        return copy_path(in, out, n);
    return convert(CP_UTF8, 1252, in, out, n);
}

#else /* the other systems open the game's bytes as they are */

bool s4r_paths_utf8(void) { return false; }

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
