/* The POSIX pieces the recompiler and the runtime use that Microsoft's
 * C library lacks; MinGW and the other systems bring their own. */
#ifndef S4R_COMPAT_H
#define S4R_COMPAT_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <stdio.h>
#include <sys/stat.h>
#include <wchar.h>
#if defined(__MINGW32__)
#include <dirent.h>
#include <strings.h>
#else
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define strtok_r strtok_s
#define strdup _strdup
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)

typedef struct S4R_DIR DIR;
struct dirent {
    char d_name[260]; /* the size of _finddata_t's name */
};
DIR *opendir(const char *path);
struct dirent *readdir(DIR *dir);
int closedir(DIR *dir);
#endif

/* The C library opens narrow paths in the ANSI code page, while SDL gives UTF-8 and
 * the game's own names are in its code page. These take UTF-8 and fall back to the
 * ANSI code page for paths that are not UTF-8. */
wchar_t *s4r_wide_path(const char *path);
FILE *s4r_fopen(const char *path, const char *mode);
int s4r_stat(const char *path, struct stat *st);
int s4r_mkdir(const char *path);
int s4r_remove(const char *path);
int s4r_rename(const char *oldpath, const char *newpath);
DIR *s4r_opendir(const char *path);
#define fopen(p, m) s4r_fopen((p), (m))
#define stat(p, s) s4r_stat((p), (s))
#define mkdir(p) s4r_mkdir((p))
#define remove(p) s4r_remove((p))
#define rename(a, b) s4r_rename((a), (b))
#define opendir(p) s4r_opendir((p))
#else
#include <dirent.h>
#include <strings.h>
#endif

/* Whether host paths are UTF-8: the process's ANSI code page is UTF-8, which the
 * manifest packaging/windows/resettlered4.manifest asks for. The game's own names are
 * Windows-1252 and are converted then (vfs.c). */
bool s4r_paths_utf8(void);
/* the game's name below a host path, and back; (size_t)-1 when it does not fit */
size_t s4r_guest_to_host(const char *in, char *out, size_t n);
size_t s4r_host_to_guest(const char *in, char *out, size_t n);

#endif
