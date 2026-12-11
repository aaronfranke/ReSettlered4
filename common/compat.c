/* opendir, readdir and closedir for Microsoft's C library (compat.h). */
#include "compat.h"

#if defined(_WIN32) && !defined(__MINGW32__)
#include <errno.h>
#include <io.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
        /* reads the path in the ANSI code page, as the callers' fopen and stat do */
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
#endif // _WIN32 and not __MINGW32__
