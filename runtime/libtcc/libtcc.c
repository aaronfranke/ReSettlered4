/* libtcc for the TinyCC build, with third_party/tinycc unchanged. It opens its files
 * with open(), which takes UTF-8 paths only where the manifest makes UTF-8 the ANSI
 * code page: Windows 10 1903 and later. */
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <stdlib.h>
#include "../../common/compat.h"

/* before tcc.h, which puts its own allocator in place of free */
static int open_utf8(const char *path, int flags, ...)
{
    wchar_t *w = s4r_wide_path(path);
    int fd = w ? _wopen(w, flags, _S_IREAD | _S_IWRITE) : -1;
    free(w);
    return fd;
}
#endif // _WIN32
#define ONE_SOURCE 1
#include "../../third_party/tinycc/tcc.h"
#ifdef _WIN32
/* function-like and after every system header, so only the calls change */
#define open(...) open_utf8(__VA_ARGS__)
#endif // _WIN32
#include "../../third_party/tinycc/libtcc.c"
