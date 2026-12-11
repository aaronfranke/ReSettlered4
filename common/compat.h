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
#include <strings.h>
#else
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define strtok_r strtok_s
#define strdup _strdup
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)
#endif

typedef struct S4R_DIR DIR;
struct dirent {
    char d_name[3 * 260]; /* the UTF-8 of WIN32_FIND_DATAW's name */
};

/* The C library opens and lists narrow paths in the ANSI code page, while SDL gives
 * UTF-8. These use UTF-8 whatever the code page, and take a path that is not UTF-8 as
 * ANSI, as the recompiler gets its arguments. */
wchar_t *s4r_wide_path(const char *path);
/* the same path in UTF-8, and in the ANSI code page, NULL if that lacks a character */
char *s4r_utf8(const char *path);
char *s4r_ansi(const char *path);
/* Windows 95, 98 and Me, whose UTF-16 file functions are stubs that fail */
bool s4r_win9x(void);
FILE *s4r_fopen(const char *path, const char *mode);
int s4r_stat(const char *path, struct stat *st);
int s4r_mkdir(const char *path);
int s4r_remove(const char *path);
int s4r_rename(const char *oldpath, const char *newpath);
DIR *s4r_opendir(const char *path);
struct dirent *s4r_readdir(DIR *dir);
int s4r_closedir(DIR *dir);
#define fopen(p, m) s4r_fopen((p), (m))
#define stat(p, s) s4r_stat((p), (s))
#define mkdir(p) s4r_mkdir((p))
#define remove(p) s4r_remove((p))
#define rename(a, b) s4r_rename((a), (b))
#define opendir(p) s4r_opendir((p))
#define readdir(d) s4r_readdir((d))
#define closedir(d) s4r_closedir((d))
#else
#include <dirent.h>
#include <strings.h>
#endif

/* The game's name below a host path, and back; (size_t)-1 when it does not fit. On
 * Windows the game's names are Windows-1252 and become UTF-8. */
size_t s4r_guest_to_host(const char *in, char *out, size_t n);
size_t s4r_host_to_guest(const char *in, char *out, size_t n);

#endif
