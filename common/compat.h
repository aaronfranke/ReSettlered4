/* The POSIX pieces the recompiler and the runtime use that Microsoft's
 * C library lacks; MinGW and the other systems bring their own. */
#ifndef S4R_COMPAT_H
#define S4R_COMPAT_H

#include <string.h>

#if defined(_WIN32) && !defined(__MINGW32__)
#include <direct.h>
#include <sys/stat.h>

#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define strtok_r strtok_s
#define strdup _strdup
#define mkdir _mkdir
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)

typedef struct S4R_DIR DIR;
struct dirent {
    char d_name[260]; /* the size of _finddata_t's name */
};
DIR *opendir(const char *path);
struct dirent *readdir(DIR *dir);
int closedir(DIR *dir);
#else
#include <dirent.h>
#include <strings.h>
#endif

#endif
